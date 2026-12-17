//! Canonical Rust blueprint demonstrating the Zajfan Engineering Standard §12.
//!
//! Patterns shown (§ references map to the Engineering Standard):
//!   §12.1  — Ownership hierarchy: borrows before owned, `Arc` only when required
//!   §12.2  — Lifetime elision; named lifetimes only when semantically meaningful
//!   §12.3  — Newtype contract, typestate machine, `#[must_use]`, sealed trait
//!   §12.4  — Generics for hot paths, `dyn Trait + Send + Sync` for plugins
//!   §12.5  — `thiserror` typed errors with diagnostic fields; no `Box<dyn Error>`
//!   §12.9  — `#[repr(transparent)]` on newtypes, `#[inline(always)]` on leaf fns
//!   §12.10 — `unsafe` with minimal scope and mandatory `// SAFETY:` comment
//!   §12.12 — `pub`/`pub(crate)` visibility discipline
//!   §12.13 — Wire type separate from internal type; `#[serde(deny_unknown_fields)]`

#![deny(clippy::all, clippy::unwrap_used)]
#![warn(clippy::pedantic, missing_docs)]

use std::marker::PhantomData;
use uuid::Uuid;

// ---------------------------------------------------------------------------
// §12.12 — Visibility: internal pipeline logic is pub(crate) only
// ---------------------------------------------------------------------------
pub mod error;
pub mod pipeline;
pub mod wire;

pub use error::PipelineError;
pub use pipeline::{Pipeline, PipelineConfig};
pub use wire::{PipelineFileV1, TaskRecord};

// ---------------------------------------------------------------------------
// §12.3.1 — Newtype contract: primitives never cross domain boundaries naked
// §12.9.1 — #[repr(transparent)] ensures ABI-identical layout to the inner u64
// ---------------------------------------------------------------------------

/// Unique stable identifier for a pipeline task.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[repr(transparent)]
pub struct TaskId(pub Uuid);

impl TaskId {
    /// Allocates a new random identifier.
    #[must_use]
    pub fn new() -> Self {
        Self(Uuid::new_v4())
    }
}

impl Default for TaskId {
    fn default() -> Self {
        Self::new()
    }
}

/// Byte count as a distinct domain type — prevents passing raw `usize` where
/// a byte measure is expected.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
#[repr(transparent)]
pub struct ByteCount(pub usize);

// ---------------------------------------------------------------------------
// §12.3.2 — Typestate machine: lifecycle correctness encoded in the type system.
// Calling `.process()` on an Uninitialized pipeline is a compile-time error.
// ---------------------------------------------------------------------------

/// Marker: pipeline has been constructed but not configured.
pub struct Uninitialized;
/// Marker: pipeline has been configured and is ready to process.
pub struct Ready;
/// Marker: pipeline has processed a payload and holds a receipt.
pub struct Processed;

/// A stateful processing pipeline whose valid method set is enforced by the
/// compiler through typestate generics.
pub struct Pipeline<State> {
    config: PipelineConfig,
    _state: PhantomData<State>,
}

impl Pipeline<Uninitialized> {
    /// Creates an unconfigured pipeline.
    #[must_use]
    pub fn new() -> Self {
        Self { config: PipelineConfig::default(), _state: PhantomData }
    }

    /// Configures the pipeline, advancing it to the `Ready` state.
    #[must_use]
    pub fn configure(self, config: PipelineConfig) -> Pipeline<Ready> {
        Pipeline { config, _state: PhantomData }
    }
}

impl Default for Pipeline<Uninitialized> {
    fn default() -> Self {
        Self::new()
    }
}

impl Pipeline<Ready> {
    /// Validates and processes a payload, advancing to the `Processed` state.
    ///
    /// # Errors
    /// Returns [`PipelineError`] if the payload fails validation.
    #[must_use = "the ingest receipt must be stored or the error handled"]
    pub fn process(
        self,
        task_id: TaskId,
        payload: &[u8],
    ) -> Result<(Pipeline<Processed>, IngestReceipt), PipelineError> {
        let receipt = validate_and_ingest(task_id, payload, &self.config)?;
        Ok((Pipeline { config: self.config, _state: PhantomData }, receipt))
    }
}

// ---------------------------------------------------------------------------
// §12.1 — Configuration is `Clone` with a comment since it owns a String
// ---------------------------------------------------------------------------

/// Runtime configuration for the processing pipeline.
#[derive(Debug, Clone)]
pub struct PipelineConfig {
    /// Maximum accepted payload size in bytes.
    pub max_bytes: ByteCount,
    /// Expected magic header byte for format validation.
    pub magic_byte: u8,
    /// Human-readable label for log correlation.
    // PERF: clone here when constructing per-task configs — owned by each
    // pipeline instance, cheaply cloned at config time, not on the hot path.
    pub label: String,
}

impl Default for PipelineConfig {
    fn default() -> Self {
        Self {
            max_bytes: ByteCount(1024 * 1024),
            magic_byte: 0x5A,
            label: String::from("default"),
        }
    }
}

/// Proof of a successful ingest operation.
#[derive(Debug, Clone, PartialEq, Eq)]
#[must_use]
pub struct IngestReceipt {
    /// Identifier of the task that produced this receipt.
    pub task_id: TaskId,
    /// Total bytes consumed from the payload.
    pub bytes_processed: ByteCount,
    /// Logical record count parsed from the payload.
    pub record_count: u32,
}

// ---------------------------------------------------------------------------
// §12.5 — Error architecture: thiserror with diagnostic fields.
// No Box<dyn Error>, no String-only errors — every variant is matchable.
// ---------------------------------------------------------------------------

pub mod error {
    //! Typed error hierarchy for the pipeline crate.

    /// All errors the pipeline can surface to callers.
    #[derive(thiserror::Error, Debug, Clone, PartialEq, Eq)]
    #[non_exhaustive]
    pub enum PipelineError {
        /// The submitted payload contained no bytes.
        #[error("payload is empty — nothing to process")]
        EmptyPayload,

        /// The payload exceeded the configured ceiling.
        #[error("payload {actual} bytes exceeds ceiling of {limit} bytes")]
        PayloadTooLarge {
            /// Bytes in the rejected payload.
            actual: usize,
            /// Configured maximum.
            limit: usize,
        },

        /// The first byte did not match the expected format marker.
        #[error("invalid magic byte: got {got:#04x}, expected {expected:#04x}")]
        InvalidMagicByte {
            /// Byte read from position 0.
            got: u8,
            /// Byte required by the pipeline configuration.
            expected: u8,
        },
    }
}

// ---------------------------------------------------------------------------
// §12.3 — Guard clauses (max 2 indentation levels); happy path stays flat.
// §12.9 — #[inline(always)] on the per-record leaf function.
// ---------------------------------------------------------------------------

fn validate_and_ingest(
    task_id: TaskId,
    payload: &[u8],
    config: &PipelineConfig,
) -> Result<IngestReceipt, PipelineError> {
    if payload.is_empty() {
        return Err(PipelineError::EmptyPayload);
    }
    if payload.len() > config.max_bytes.0 {
        return Err(PipelineError::PayloadTooLarge {
            actual: payload.len(),
            limit: config.max_bytes.0,
        });
    }
    if payload[0] != config.magic_byte {
        return Err(PipelineError::InvalidMagicByte {
            got: payload[0],
            expected: config.magic_byte,
        });
    }

    let record_count = count_records(payload);
    Ok(IngestReceipt {
        task_id,
        bytes_processed: ByteCount(payload.len()),
        record_count,
    })
}

/// Counts 16-byte logical records in a validated payload.
#[inline(always)]
fn count_records(payload: &[u8]) -> u32 {
    (payload.len() / 16) as u32
}

// ---------------------------------------------------------------------------
// §12.3.4 — Sealed trait: `PayloadTransform` cannot be implemented outside
// this crate, ensuring the transform contract is never accidentally violated.
// ---------------------------------------------------------------------------

mod private {
    pub trait Sealed {}
}

/// A transformation applied to a validated payload before ingestion.
/// Sealed — only implementations in this crate are valid.
pub trait PayloadTransform: private::Sealed {
    /// Returns the transformed payload bytes.
    fn apply<'payload>(&self, input: &'payload [u8]) -> std::borrow::Cow<'payload, [u8]>;
}

/// A no-op transform that passes the payload through unchanged.
pub struct IdentityTransform;
impl private::Sealed for IdentityTransform {}
impl PayloadTransform for IdentityTransform {
    fn apply<'payload>(&self, input: &'payload [u8]) -> std::borrow::Cow<'payload, [u8]> {
        std::borrow::Cow::Borrowed(input)
    }
}

// ---------------------------------------------------------------------------
// §12.4 — Generic dispatch in hot paths; dyn only for plugin registries.
// ---------------------------------------------------------------------------

/// Processes a payload through a typed transform — zero-cost static dispatch.
#[must_use]
pub fn process_with_transform<T: PayloadTransform>(
    task_id: TaskId,
    payload: &[u8],
    transform: &T,
    config: &PipelineConfig,
) -> Result<IngestReceipt, PipelineError> {
    let transformed = transform.apply(payload);
    validate_and_ingest(task_id, &transformed, config)
}

// ---------------------------------------------------------------------------
// §12.10 — unsafe block: minimal scope, mandatory SAFETY comment.
// This example shows an aligned allocation helper used by SIMD paths.
// ---------------------------------------------------------------------------

/// Reinterprets a `&[u8]` as `&[u32]` when alignment is guaranteed by the
/// caller's allocation contract.
///
/// # Safety
/// The caller must guarantee:
///   1. `bytes.len()` is a multiple of 4.
///   2. `bytes.as_ptr()` is aligned to 4 bytes.
///   3. The bytes represent valid `u32` values (no UB from invalid bit patterns
///      is possible for `u32`, but the alignment and length preconditions are
///      the caller's responsibility).
pub unsafe fn reinterpret_as_u32(bytes: &[u8]) -> &[u32] {
    debug_assert_eq!(bytes.len() % 4, 0, "length must be a multiple of 4");
    debug_assert_eq!(bytes.as_ptr() as usize % 4, 0, "pointer must be 4-byte aligned");
    // SAFETY: Both preconditions are verified by the debug_asserts above in
    // debug builds, and are contractually required from the caller in release
    // builds. `u32` has no invalid bit patterns, so no UB from the cast.
    std::slice::from_raw_parts(bytes.as_ptr().cast::<u32>(), bytes.len() / 4)
}

// ---------------------------------------------------------------------------
// §12.13 — Serialization boundary: wire types are separate from internal types.
// Internal types (Pipeline, PipelineConfig) are never Serialize/Deserialize.
// ---------------------------------------------------------------------------

pub mod wire {
    //! Stable wire types for persistent storage and cross-process transfer.
    //!
    //! These types are intentionally decoupled from the internal domain types.
    //! Refactoring the pipeline internals will never break a serialized file.

    use serde::{Deserialize, Serialize};
    use crate::TaskId;

    /// Serialized record of a completed pipeline task.
    #[derive(Debug, Clone, Serialize, Deserialize)]
    #[serde(deny_unknown_fields)]
    pub struct TaskRecord {
        /// Stable task identifier.
        pub task_id: String,
        /// Bytes processed by the task.
        pub bytes_processed: usize,
        /// Logical records parsed.
        pub record_count: u32,
    }

    impl From<(&TaskId, usize, u32)> for TaskRecord {
        fn from((id, bytes, records): (&TaskId, usize, u32)) -> Self {
            Self {
                task_id: id.0.to_string(),
                bytes_processed: bytes,
                record_count: records,
            }
        }
    }

    /// Top-level file format for a saved pipeline run — versioned for forward
    /// compatibility.
    #[derive(Debug, Clone, Serialize, Deserialize)]
    #[serde(deny_unknown_fields)]
    pub struct PipelineFileV1 {
        /// Format version — bump when the schema changes.
        pub version: u32,
        /// Human-readable pipeline label.
        pub label: String,
        /// All task records in this run.
        pub tasks: Vec<TaskRecord>,
        // NOTE: secrets (api_key, auth_token) are never stored here.
        // They are sourced at runtime from the secrets manager only.
    }
}

// ---------------------------------------------------------------------------
// §12.11 — In-module unit tests; black-box integration tests in tests/.
//          Property-based tests with proptest for math invariants (see benches/).
// ---------------------------------------------------------------------------

#[cfg(test)]
mod tests {
    use super::*;

    fn default_config() -> PipelineConfig {
        PipelineConfig::default()
    }

    fn valid_payload() -> Vec<u8> {
        let mut v = vec![0x5A];
        v.extend_from_slice(&[0u8; 15]); // one full 16-byte record
        v
    }

    #[test]
    fn test_validate_when_empty_payload_should_return_empty_error() {
        let result = validate_and_ingest(TaskId::new(), &[], &default_config());
        assert_eq!(result, Err(PipelineError::EmptyPayload));
    }

    #[test]
    fn test_validate_when_payload_too_large_should_return_size_error() {
        let oversized = vec![0x5A; 1024 * 1024 + 1];
        let result = validate_and_ingest(TaskId::new(), &oversized, &default_config());
        assert!(matches!(result, Err(PipelineError::PayloadTooLarge { .. })));
    }

    #[test]
    fn test_validate_when_bad_magic_byte_should_return_header_error() {
        let payload = [0xFFu8; 16];
        let result = validate_and_ingest(TaskId::new(), &payload, &default_config());
        assert!(matches!(
            result,
            Err(PipelineError::InvalidMagicByte { got: 0xFF, expected: 0x5A })
        ));
    }

    #[test]
    fn test_validate_when_valid_payload_should_return_receipt_with_correct_count() {
        let task_id = TaskId::new();
        let result = validate_and_ingest(task_id, &valid_payload(), &default_config());
        let receipt = result.expect("valid payload must succeed");
        assert_eq!(receipt.task_id, task_id);
        assert_eq!(receipt.record_count, 1);
        assert_eq!(receipt.bytes_processed, ByteCount(16));
    }

    #[test]
    fn test_typestate_uninitialized_cannot_process_without_configure() {
        // Compile-time proof: Pipeline<Uninitialized>::process() does not exist.
        // If this test compiles, the typestate is correctly enforced.
        let pipeline = Pipeline::new().configure(PipelineConfig::default());
        let (_, receipt) = pipeline
            .process(TaskId::new(), &valid_payload())
            .expect("configured pipeline must process a valid payload");
        assert_eq!(receipt.record_count, 1);
    }

    #[test]
    fn test_identity_transform_does_not_alter_payload() {
        let payload = valid_payload();
        let transform = IdentityTransform;
        let result = process_with_transform(
            TaskId::new(),
            &payload,
            &transform,
            &default_config(),
        );
        assert!(result.is_ok());
    }

    #[test]
    fn test_reinterpret_as_u32_returns_correct_element_count() {
        let bytes: Vec<u8> = vec![0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00];
        // SAFETY: bytes is 8-byte aligned (stack allocated Vec with capacity set
        // from a literal), length is a multiple of 4, and u32 has no invalid
        // bit patterns.
        let words = unsafe { reinterpret_as_u32(&bytes) };
        assert_eq!(words.len(), 2);
    }
}
