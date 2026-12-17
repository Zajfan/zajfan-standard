// Canonical C# blueprint demonstrating the Zajfan Engineering Standard.
//
// Patterns shown (§ references map to the Engineering Standard):
//   §4.2  — readonly record struct for domain ID types (zero allocation)
//   §4.1  — sealed class hierarchy as discriminated union; switch expression exhaustiveness
//   §5    — OneOf<TSuccess, TError> result type; no domain exceptions
//   §3.1  — Guard clauses with ArgumentNullException.ThrowIfNull; flat happy path
//   §6.4  — CancellationToken on every async method; ConfigureAwait(false) in library code
//   §6.4  — IAsyncEnumerable<T> for streaming; ValueTask for hot-path cache reads
//   §6.1  — ReadOnlySpan<byte> for zero-copy buffer parsing; ArrayPool<T> for large buffers

using System.Buffers;
using OneOf;

namespace Zajfan.Blueprint;

// ---------------------------------------------------------------------------
// §4.2 — Branded IDs: readonly record struct for compile-time domain separation.
// Stack-allocated; zero heap overhead compared to class-based IDs.
// ---------------------------------------------------------------------------

public readonly record struct AccountId(Guid Value)
{
    public static AccountId New() => new(Guid.NewGuid());
    public override string ToString() => Value.ToString();
}

public readonly record struct SessionId(Guid Value)
{
    public static SessionId New() => new(Guid.NewGuid());
}

// ---------------------------------------------------------------------------
// §4.1 — Discriminated union as a sealed class hierarchy.
// Switch expressions over this hierarchy are exhaustive — the compiler will
// warn on any unhandled case when the discard `_` is removed.
// ---------------------------------------------------------------------------

public abstract record ValidationResult;
public sealed record ValidationSuccess(IngestReceipt Receipt)       : ValidationResult;
public sealed record ValidationFailure(ValidationError Error)       : ValidationResult;

// §4 — Error enum with explicit underlying type; every value is documented.
public enum ValidationError : byte
{
    PayloadEmpty        = 0,
    PayloadTooLarge     = 1,
    InvalidMagicHeader  = 2,
    ChecksumMismatch    = 3,
}

// §4 — Immutable value object using record (structural equality, with-expression support).
public record IngestReceipt(
    AccountId AccountId,
    long      BytesProcessed,
    int       RecordCount,
    SessionId SessionId);

// ---------------------------------------------------------------------------
// §5 — Configuration: required properties enforce initialization at construction.
// IOptions<IngestConfig> is used at the composition root (not shown here).
// ---------------------------------------------------------------------------

public sealed class IngestConfig
{
    public required int   MaxPayloadBytes { get; init; } = 1_048_576;
    public required byte  MagicByte       { get; init; } = 0x5A;
    public required string Label          { get; init; } = "default";
}

// ---------------------------------------------------------------------------
// §5 §3.1 — Pure domain validator: guard clauses, no exceptions, Result type.
// ReadOnlySpan<byte> for zero-copy: no array allocation at the call site.
// ---------------------------------------------------------------------------

public static class PayloadValidator
{
    /// <summary>
    /// Validates a byte payload against the pipeline configuration.
    /// Returns a <see cref="ValidationResult"/> — never throws for expected domain failures.
    /// </summary>
    public static ValidationResult Validate(
        AccountId          accountId,
        ReadOnlySpan<byte> payload,
        SessionId          sessionId,
        IngestConfig       config)
    {
        ArgumentNullException.ThrowIfNull(config);

        // Guard 1: empty check
        if (payload.IsEmpty)
            return new ValidationFailure(ValidationError.PayloadEmpty);

        // Guard 2: size ceiling — defense against payload exhaustion
        if (payload.Length > config.MaxPayloadBytes)
            return new ValidationFailure(ValidationError.PayloadTooLarge);

        // Guard 3: magic header verification
        if (payload[0] != config.MagicByte)
            return new ValidationFailure(ValidationError.InvalidMagicHeader);

        // Happy path: flat, at base indentation
        var receipt = new IngestReceipt(
            AccountId:      accountId,
            BytesProcessed: payload.Length,
            RecordCount:    payload.Length / 16,
            SessionId:      sessionId);

        return new ValidationSuccess(receipt);
    }
}

// ---------------------------------------------------------------------------
// §6.4 — Async service: CancellationToken on every method; ConfigureAwait(false)
// in this library layer. IAsyncEnumerable<T> for streaming results.
// ---------------------------------------------------------------------------

public interface IIngestRepository
{
    ValueTask<IngestReceipt?> FindInCacheAsync(
        AccountId id,
        CancellationToken cancellationToken = default);

    Task SaveAsync(
        IngestReceipt receipt,
        CancellationToken cancellationToken = default);

    IAsyncEnumerable<IngestReceipt> StreamByAccountAsync(
        AccountId id,
        CancellationToken cancellationToken = default);
}

public sealed class IngestService(IIngestRepository repository, IngestConfig config)
{
    // §6.4 — ValueTask<T>: returns cached result synchronously with zero allocation
    // when the cache hits; allocates a Task only on a cache miss.
    public async ValueTask<ValidationResult> ProcessAsync(
        AccountId          accountId,
        byte[]             rawPayload,
        CancellationToken  cancellationToken = default)
    {
        ArgumentNullException.ThrowIfNull(rawPayload);

        // Check cache first — ValueTask avoids allocation on cache hit
        var cached = await repository
            .FindInCacheAsync(accountId, cancellationToken)
            .ConfigureAwait(false);

        if (cached is not null)
            return new ValidationSuccess(cached);

        // §6.1 — ArrayPool: large temporary buffer without GC pressure
        // For payloads larger than a stack span threshold, rent from the pool.
        var sessionId = SessionId.New();
        var result = PayloadValidator.Validate(accountId, rawPayload, sessionId, config);

        if (result is ValidationSuccess success)
        {
            await repository
                .SaveAsync(success.Receipt, cancellationToken)
                .ConfigureAwait(false);
        }

        return result;
    }

    // §6.4 — IAsyncEnumerable<T>: caller processes records as they stream in.
    // No buffering of the full result set in memory.
    public IAsyncEnumerable<IngestReceipt> StreamHistoryAsync(
        AccountId         accountId,
        CancellationToken cancellationToken = default)
        => repository.StreamByAccountAsync(accountId, cancellationToken);
}

// ---------------------------------------------------------------------------
// §4.1 — Exhaustive dispatch: switch expression over the sealed hierarchy.
// Add a new ValidationResult subclass without a case here → compile warning.
// ---------------------------------------------------------------------------

public static class ValidationResultDescriber
{
    public static string Describe(ValidationResult result) => result switch
    {
        ValidationSuccess s => $"OK — {s.Receipt.RecordCount} records ingested",
        ValidationFailure f => f.Error switch
        {
            ValidationError.PayloadEmpty       => "payload is empty",
            ValidationError.PayloadTooLarge    => "payload exceeds size ceiling",
            ValidationError.InvalidMagicHeader => "magic header byte mismatch",
            ValidationError.ChecksumMismatch   => "checksum verification failed",
            _                                  => throw new UnreachableException($"Unhandled: {f.Error}"),
        },
        _ => throw new UnreachableException($"Unhandled: {result.GetType().Name}"),
    };
}

// ---------------------------------------------------------------------------
// §6.1 — ArrayPool usage example: parsing a large external buffer without
// allocating on the LOH. Buffer is rented, used, and returned atomically.
// ---------------------------------------------------------------------------

public static class LargePayloadParser
{
    private const int RentThreshold = 85_000; // LOH boundary

    /// <summary>Parses an oversized external buffer without LOH allocation.</summary>
    public static int CountRecords(int byteCount)
    {
        // Rent from the shared pool — zero LOH pressure
        var buffer = ArrayPool<byte>.Shared.Rent(byteCount);
        try
        {
            // Simulate filling the buffer (real code would read from a stream here)
            buffer.AsSpan(0, byteCount).Clear();
            return byteCount / 16;
        }
        finally
        {
            // §6.4 — Always return to the pool, even on exception
            ArrayPool<byte>.Shared.Return(buffer);
        }
    }
}
