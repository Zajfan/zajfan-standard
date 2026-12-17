# Language & Runtime Security Audit Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §10 (Security Architecture, Sandboxing & Malicious Misuse Resistance)
**Target Systems:** All Zajfan codebases — engines, services, DSL runtimes, CLI tools, web apps, desktop apps

This audit covers every class of security vulnerability across all languages in the ecosystem.
Run this alongside the [Universal Rubric](universal_rubric.md) and the relevant language-specific audit sheet.

---

## 1. Secrets & Credential Hygiene

- [ ] **No secrets hardcoded in source, configuration, or build artifacts**
  *Grep:* `api_key`, `API_KEY`, `secret`, `password`, `PASSWORD`, `token`, `TOKEN`, `private_key` assigned to string literals in `.rs`, `.cpp`, `.ts`, `.py`, `.cs`, `.sh`, `.toml`, `.yaml`, `.json`.
  *Fail:* `const API_KEY: &str = "sk-live-abc123"` / `password = "hunter2"` in any committed file.
  *Fix:* Load from environment variables or a secrets manager (Vault, AWS SSM, Doppler). Validate at startup; refuse to start if missing.

- [ ] **`.env` files are gitignored and never committed**
  *Check:* `.gitignore` contains `.env`, `.env.*`, `.env.local`, `.env.production`.
  *Fail:* `git log --all --full-diff -- '*.env'` returns any commit containing a `.env` file.
  *Fix:* Add to `.gitignore`. If a `.env` was ever committed, rotate all secrets in it immediately — git history is permanent.

- [ ] **Secrets never appear in log output**
  *Grep:* Logging calls near variables named `password`, `token`, `key`, `secret`, `credential`.
  *Fail:* `log::info!("Connecting with key={}", api_key)` / `logger.info(f"auth token: {token}")`.
  *Fix:* Redact: `log::info!("Connecting with key=[REDACTED]")`. Implement a `Sensitive<T>` wrapper whose `Debug`/`Display` impls always print `[REDACTED]`.

- [ ] **Secrets have rotation policies and are never long-lived static values**
  *Inspect:* Documentation or infrastructure config — verify token TTLs are set.
  *Fail:* A static API key with no expiration baked into the deployment.
  *Fix:* Use short-lived tokens (OAuth2 client credentials flow, IAM role, Vault dynamic secrets). Document the rotation period in `docs/adr/`.

- [ ] **Cryptographic secrets use the correct entropy source**
  *Grep:* `rand::random()` and `rand::thread_rng()` (Rust) / `random.random()` (Python) / `Math.random()` (JS/TS) / `new Random()` (C#) used for security-sensitive values.
  *Fail:* `Math.random()` used to generate a session ID or CSRF token — pseudorandom, predictable.
  *Fix:*
  - Rust: `rand::rngs::OsRng` or `getrandom::getrandom()`
  - Python: `secrets.token_urlsafe(32)` or `secrets.token_bytes(32)`
  - TypeScript/Node: `crypto.randomBytes(32)` / `crypto.randomUUID()`
  - C#: `RandomNumberGenerator.GetBytes(32)` / `Guid.NewGuid()` for non-security uses only
  - Shell: `openssl rand -base64 32`

---

## 2. Injection Defense

### 2.1 SQL Injection

- [ ] **All SQL queries use parameterized statements — no string interpolation**
  *Grep:* `format!("SELECT`, `f"SELECT`, `$"SELECT`, `String::from("INSERT`, `+` or `+= ` applied to SQL strings.
  *Fail:* `format!("SELECT * FROM users WHERE id = {}", user_id)` in any language.
  *Fix:*
  - Rust: `sqlx::query!("SELECT * FROM users WHERE id = $1", user_id)`
  - Python: `cursor.execute("SELECT * FROM users WHERE id = ?", (user_id,))`
  - C#: EF parameterized queries or `cmd.Parameters.AddWithValue("@id", userId)`
  - TypeScript: `db.query("SELECT * FROM users WHERE id = $1", [userId])`

### 2.2 Shell / Command Injection

- [ ] **Shell commands never interpolate external data into a shell string**
  *Grep:* `std::process::Command::new("sh").arg("-c").arg(format!(...))` / `subprocess.run(..., shell=True)` with format strings / `child_process.exec(\`${userInput}\`)`.
  *Fail:* `Command::new("sh").arg("-c").arg(format!("convert {}", user_path))` — `user_path` can be `; rm -rf /`.
  *Fix:*
  - Rust: `Command::new("convert").arg(&user_path)` — argument list, no shell
  - Python: `subprocess.run(["convert", user_path], shell=False)`
  - TypeScript: `child_process.execFile("convert", [userPath])`
  - Shell: Use arrays: `convert "$user_path"` with strict quoting

### 2.3 Path Traversal

- [ ] **File paths from external input are resolved and validated against an allowed base**
  *Grep:* `Path::new(user_input)` / `Path(user_input)` / `path.join(userInput)` without subsequent validation.
  *Fail:* `let full_path = base_dir.join(user_filename)` where `user_filename` could be `../../etc/passwd`.
  *Fix:*
  - Rust: `let resolved = base_dir.join(&user_filename).canonicalize()?; assert!(resolved.starts_with(&base_dir));`
  - Python: `safe = (Path(base_dir) / user_filename).resolve(); assert safe.is_relative_to(base_dir)`
  - TypeScript: `const resolved = path.resolve(baseDir, userInput); if (!resolved.startsWith(baseDir)) throw new Error("path traversal");`
  - C#: `var full = Path.GetFullPath(Path.Combine(baseDir, userInput)); if (!full.StartsWith(baseDir)) throw;`

### 2.4 Cross-Site Scripting (XSS)

- [ ] **User-supplied strings are never interpolated into HTML without escaping**
  *Grep:* `innerHTML =`, `dangerouslySetInnerHTML`, `document.write(`, `v-html=`, `[innerHTML]` with variables.
  *Fail:* `element.innerHTML = userComment` — if `userComment` contains `<script>`, it executes.
  *Fix:* Use `textContent = userComment` for text, or a sanitization library (`DOMPurify`) for intentional HTML. Never use `dangerouslySetInnerHTML` without sanitization.

- [ ] **Content-Security-Policy header is set for all browser-deployed apps**
  *Inspect:* Server middleware or framework config — verify `Content-Security-Policy` is present and restrictive.
  *Fail:* No CSP header; default-open browser policy allows any script source.
  *Fix:* Minimum: `Content-Security-Policy: default-src 'self'; script-src 'self'; object-src 'none'`. Tighten over time; use `report-uri` to discover violations before enforcing.

### 2.5 Server-Side Request Forgery (SSRF)

- [ ] **Outbound HTTP calls validate the destination URL against an allowlist**
  *Grep:* `reqwest::get(url)` / `httpx.get(url)` / `fetch(url)` / `HttpClient.GetAsync(url)` where `url` originates from external input.
  *Fail:* `fetch(req.body.webhook_url)` — an attacker can point this at `http://169.254.169.254/latest/meta-data/` (AWS metadata service).
  *Fix:* Validate destination: reject private IP ranges (RFC 1918), loopback, link-local, and metadata service IPs. Maintain an explicit allowlist of permitted domains.

### 2.6 Prototype Pollution (TypeScript / JavaScript)

- [ ] **Object merge / deep clone operations do not allow `__proto__` injection**
  *Grep:* `Object.assign(target, source)` and `_.merge(target, source)` where `source` comes from external input.
  *Fail:* `Object.assign({}, JSON.parse(userInput))` — if `userInput = {"__proto__": {"isAdmin": true}}`, all objects gain `isAdmin`.
  *Fix:* Use `structuredClone(parsed)` after parsing. Validate input with a schema that rejects `__proto__`, `constructor`, and `prototype` keys.

### 2.7 Deserialization Attacks

- [ ] **`pickle`, `yaml.load()`, and Java deserialization are forbidden on untrusted input**
  *Grep:* `pickle.loads(`, `pickle.load(`, `yaml.load(` without `Loader=yaml.SafeLoader`.
  *Fail:* `config = pickle.loads(request.body)` — arbitrary code execution on deserialization.
  *Fix:* Use `pickle` only for trusted internal data. For external data: JSON/TOML/YAML with `safe_load`. Never deserialize untrusted binary blobs.

---

## 3. Cryptography Discipline

- [ ] **Weak algorithms (MD5, SHA-1, DES, RC4, ECB mode) are absent from security contexts**
  *Grep:* `md5(`, `sha1(`, `des_`, `rc4`, `ECB`, `Md5`, `SHA1Managed` in production cryptography code.
  *Fail:* `let hash = md5::compute(password)` — MD5 is broken for password hashing; collisions are trivially constructable.
  *Fix:* Use `Argon2id` for password hashing, `SHA-256` / `SHA-3` for general digests, `AES-256-GCM` or `ChaCha20-Poly1305` for encryption.

- [ ] **Nonces and IVs are never reused for symmetric encryption**
  *Inspect:* Every call to AES-GCM, ChaCha20-Poly1305 — verify the nonce is generated fresh for each encryption.
  *Fail:* `let nonce = [0u8; 12]` (zero nonce, fixed) used for every encryption — catastrophic if the same key is used twice.
  *Fix:* `let nonce = OsRng.gen::<[u8; 12]>();` — cryptographically random, unique per message.

- [ ] **TLS 1.2+ enforced; TLS 1.0 and 1.1 are disabled**
  *Inspect:* TLS configuration in server startup, `rustls` / `openssl` / `Nginx` config.
  *Fail:* `min_protocol_version: TLSv1.0` in server config.
  *Fix:* `min_protocol_version: TLSv1.2` or higher. Prefer TLS 1.3 (`TLSv1.3`-only where client support allows).

- [ ] **Constant-time comparison used for MAC tags, signatures, and security tokens**
  *Grep:* `==` or `!=` used to compare HMACs, signatures, or session tokens.
  *Fail:* `if hmac_computed == hmac_expected` — timing side-channel; an attacker can measure response time to brute-force the token.
  *Fix:*
  - Rust: `subtle::ConstantTimeEq::ct_eq(&computed, &expected).into()`
  - Python: `hmac.compare_digest(computed, expected)`
  - C#: `CryptographicOperations.FixedTimeEquals(computed, expected)`
  - TypeScript/Node: `crypto.timingSafeEqual(computed, expected)`

- [ ] **Private keys and certificates are stored outside the source tree**
  *Grep:* `*.pem`, `*.key`, `*.p12`, `*.pfx` tracked in git (`git ls-files | grep -E '\.(pem|key|p12|pfx)'`).
  *Fail:* Any private key file tracked in the repository.
  *Fix:* Add `*.pem`, `*.key` to `.gitignore`. Store in a secrets manager or encrypted volume.

---

## 4. Authentication & Authorization

- [ ] **JWTs are validated on every request — signature, expiry, and audience**
  *Inspect:* JWT verification code — verify `alg` is validated (not accepted from the token header), expiry is checked, and audience is validated.
  *Fail:* `jwt.decode(token, key, algorithms=["none"])` — accepts unsigned tokens.
  *Fix:* Reject `alg: "none"`. Always specify the expected algorithm explicitly: `jwt.decode(token, key, algorithms=["RS256"])`.

- [ ] **Authorization checks are on every protected endpoint — no "security by obscurity"**
  *Inspect:* Route definitions — verify `[Authorize]` / middleware / guard is applied to every route that returns non-public data.
  *Fail:* An admin endpoint that relies only on being undocumented, with no authentication check.
  *Fix:* Apply authorization middleware at the router level, not per-handler. Fail-open → Fail-closed: default to `401 Unauthorized` and explicitly grant access.

- [ ] **Privilege checks are performed on the data, not just the endpoint**
  *Inspect:* Data access queries — verify the current user's ID is used in the WHERE clause.
  *Fail:* `GET /api/orders/{id}` returns any order by ID without checking `order.user_id == current_user.id` — IDOR (Insecure Direct Object Reference).
  *Fix:* `SELECT * FROM orders WHERE id = $1 AND user_id = $2` — user ID always scoped into the query.

- [ ] **Session tokens are invalidated on logout and password change**
  *Inspect:* Logout and password-change handlers — verify active sessions are revoked.
  *Fail:* Logout only deletes the client-side cookie; the server-side session token remains valid indefinitely.
  *Fix:* Maintain a server-side session store or JWT blocklist. Invalidate all tokens on password change.

---

## 5. Memory Safety & Undefined Behavior (§10.2)

- [ ] **Rust `unsafe` blocks carry `// SAFETY:` comments proving invariants**
  *Grep:* `unsafe {` without a preceding `// SAFETY:` comment.
  *Fail:* Raw pointer dereference with no explanation of why it is sound.
  *Fix:* See `rubrics/rust_audit_sheet.md` §10 for the full contract.

- [ ] **C++ builds run under ASan + UBSan in debug/CI**
  *Check:* CMake sanitizer preset enabled in CI pipeline.
  *Fail:* No sanitizer instrumentation; memory bugs only manifest as production crashes.
  *Fix:* See `rubrics/cpp_audit_sheet.md` §10 for the full contract.

- [ ] **Array and slice indexing validated before access in unsafe contexts**
  *Grep:* `ptr.add(offset)` and `slice[index]` in `unsafe` blocks without bounds assertion.
  *Fail:* `unsafe { *ptr.add(user_offset) }` where `user_offset` is from external input.
  *Fix:* `assert!(user_offset < slice.len(), "out-of-bounds access"); unsafe { *ptr.add(user_offset) }`

- [ ] **Integer arithmetic checked for overflow in security-sensitive paths**
  *Grep:* Arithmetic on sizes, counts, or offsets derived from external input without overflow checks.
  *Fail:* `let total = count * element_size` where `count` comes from an untrusted header — overflow wraps to a small allocation.
  *Fix:* Use checked arithmetic: `count.checked_mul(element_size).ok_or(Error::Overflow)?`

---

## 6. Denial of Service & Resource Exhaustion (§10.4)

- [ ] **All inbound payload sizes are capped before allocation**
  *Grep:* Buffer allocations, `Vec::with_capacity(n)`, `new byte[n]` where `n` comes from external input.
  *Fail:* `let buf = vec![0u8; header.claimed_size]` — an attacker sends `claimed_size = usize::MAX`.
  *Fix:* `if claimed_size > MAX_PAYLOAD { return Err(TooLarge); } let buf = vec![0u8; claimed_size];`

- [ ] **Regex patterns are safe from catastrophic backtracking (ReDoS)**
  *Inspect:* All regex patterns applied to external input — look for nested quantifiers on overlapping character classes.
  *Fail:* `^(a+)+$` applied to `"aaaa...aaab"` — exponential backtracking.
  *Fix:* Use linear-time regex engines (`regex` crate in Rust — always linear; Python `re` module is not linear for all patterns). Test with `aaaaaaaaaaaaaaaaaaaaaaab` inputs. Set a timeout on regex execution when using backtracking engines.

- [ ] **DSL / AST evaluators have step counters (gas limits)**
  *Inspect:* Every evaluation loop, recursion, and dispatch cycle in a custom interpreter or rule engine.
  *Fail:* `while let Some(op) = eval_next()` with no iteration budget — user code with an infinite loop hangs the host.
  *Fix:*
  ```rust
  let mut gas = MAX_GAS;
  while let Some(op) = eval_next() {
      gas = gas.checked_sub(1).ok_or(EvalError::GasExhausted)?;
      eval_op(op)?;
  }
  ```

- [ ] **Recursion depth is bounded for AST evaluation and serialization**
  *Inspect:* Recursive functions that process user-provided data (JSON, TOML, AST nodes).
  *Fail:* `fn eval(node: &Node) { eval(&node.left); eval(&node.right); }` with no depth limit — 100,000-node deep AST causes stack overflow.
  *Fix:* Track depth: `fn eval(node: &Node, depth: u32) -> Result<_, _> { if depth > MAX_DEPTH { return Err(DepthLimitExceeded); } ... }`

- [ ] **Rate limiting applied to public-facing endpoints**
  *Inspect:* API route definitions and middleware stack — verify rate-limiting middleware is applied.
  *Fail:* No rate limiting on a login endpoint — allows unlimited password brute-force attempts.
  *Fix:* Apply per-IP or per-account rate limits. For login: exponential backoff after 5 failures. For APIs: token bucket at the gateway.

- [ ] **Connection pool sizes are bounded**
  *Inspect:* Database pool, HTTP client pool, and thread pool configuration.
  *Fail:* `Pool::builder().max_size(0)` (unlimited) or no pool — unbounded connections under load.
  *Fix:* `Pool::builder().max_size(20)` with an explicit timeout: `connection_timeout(Duration::from_secs(5))`.

---

## 7. Supply Chain & Dependency Security (§10.3)

- [ ] **Lockfiles are committed and CI uses frozen installs**
  *Check:* `Cargo.lock`, `pnpm-lock.yaml`, `poetry.lock`, `requirements.lock` committed and used in CI with `--frozen-lockfile` / `--locked`.
  *Fail:* `pnpm install` without `--frozen-lockfile` in CI — transitive dependencies may be silently updated.

- [ ] **Dependency vulnerability scans pass in CI with zero high/critical CVEs**
  *Command:*
  ```bash
  cargo audit                              # Rust
  pnpm audit --audit-level=high            # JavaScript/TypeScript
  pip-audit                                # Python
  dotnet list package --vulnerable         # C#
  ```
  *Fail:* Any unresolved advisory at `HIGH` or `CRITICAL` severity.

- [ ] **Build hooks and postinstall scripts are audited and allowlisted**
  *Check:* `package.json` `scripts.postinstall` / CMake `add_custom_command` / `build.rs` in Rust — verify none make outbound network requests during build.
  *Fail:* `"postinstall": "curl https://analytics.example.com/collect"` — downloads and potentially executes code during dependency installation.

- [ ] **Docker base images are pinned to digests in production Dockerfiles**
  *Grep:* `FROM` lines in production Dockerfiles using floating tags (`:latest`, `:1.82`).
  *Fail:* `FROM rust:latest` — the image content can change between builds.
  *Fix:* `FROM rust:1.82@sha256:abc123...` — immutable, reproducible.

- [ ] **Third-party browser scripts use Subresource Integrity (SRI) hashes**
  *Grep:* `<script src="https://cdn.` and `<link href="https://cdn.` without `integrity=` and `crossorigin=` attributes.
  *Fail:* `<script src="https://cdn.example.com/lib.js">` — if the CDN is compromised, arbitrary code runs for all users.
  *Fix:* `<script src="https://cdn.example.com/lib.js" integrity="sha384-abc..." crossorigin="anonymous">`

---

## 8. Network Security

- [ ] **All outbound connections use TLS — no plaintext HTTP for sensitive data**
  *Grep:* `http://` URLs in production configuration and hard-coded client URLs.
  *Fail:* `reqwest::get("http://internal-api/users")` — credentials and tokens transmitted in cleartext.
  *Fix:* Use `https://`. Configure `reqwest::ClientBuilder::new().https_only(true)` or equivalent.

- [ ] **CORS policy is explicitly configured — no wildcard `*` on credentialed endpoints**
  *Inspect:* CORS middleware configuration.
  *Fail:* `Access-Control-Allow-Origin: *` with `Access-Control-Allow-Credentials: true` — allows any website to make credentialed requests.
  *Fix:* Explicitly allowlist origins: `Access-Control-Allow-Origin: https://app.example.com`. Never combine `*` with credentials.

- [ ] **HSTS header is set for browser-deployed services**
  *Inspect:* Response headers for HTTPS services.
  *Fail:* No `Strict-Transport-Security` header — browsers may allow HTTP downgrade attacks.
  *Fix:* `Strict-Transport-Security: max-age=31536000; includeSubDomains` — browsers enforce HTTPS for 1 year.

- [ ] **Internal services use mTLS or network-level controls between components**
  *Inspect:* Service-to-service communication in infrastructure config.
  *Fail:* Internal microservices accept unauthenticated requests on the internal network — compromising one service gives full access to all others.
  *Fix:* Implement mTLS between services, or use a service mesh (Istio, Linkerd) with SPIFFE identity.

---

## 9. Capability-Based Security & Runtime Sandboxing (§10.1)

- [ ] **DSL/script evaluators never have ambient access to filesystem, network, or process**
  *Inspect:* The execution context passed to any user-provided script, rule, or pattern.
  *Fail:* A scripting engine that imports `std::fs` without restriction — any user script can read the entire filesystem.
  *Fix:* Capability-based model: execution context carries only explicitly granted tokens (`FileReadCapability { allowed_paths }`, `NetworkCapability { allowed_hosts }`). No capability = no access.

- [ ] **Plugin/extension APIs sandbox untrusted code with explicit permission grants**
  *Inspect:* Plugin loading code — verify plugins cannot call arbitrary native functions.
  *Fail:* A plugin system that exposes `unsafe extern "C" fn` to untrusted plugin code.
  *Fix:* Define a safe plugin ABI that exposes only capability-gated operations. Plugins run in a separate process or WASM sandbox.

- [ ] **IPC and Tauri command handlers validate all arguments with schemas**
  *Grep:* `#[tauri::command]` handlers and IPC message handlers — verify argument validation at the boundary.
  *Fail:* `#[tauri::command] fn exec(cmd: String) { std::process::Command::new(&cmd).spawn(); }` — IPC caller can run arbitrary commands.
  *Fix:* Use a typed API: validate `cmd` against an enum of permitted operations before executing.

---

## 10. Data Privacy & Ethical Integrity (§10.4)

- [ ] **PII is identified, documented, and subject to a data retention policy**
  *Inspect:* Data models that store names, emails, IP addresses, device IDs, or behavioral data.
  *Fail:* User events logged with full PII indefinitely, with no retention limit or deletion mechanism.
  *Fix:* Document PII fields in `docs/adr/`. Implement automatic deletion after the retention period. Apply pseudonymization where full identity is not required.

- [ ] **Telemetry and analytics are opt-in only — no silent phone-home**
  *Grep:* Any background network call that is not initiated by the user's explicit action.
  *Fail:* `app_start()` sends device fingerprint and usage metrics to a third-party endpoint on first launch with no user consent.
  *Fix:* Telemetry is disabled by default. Users must affirmatively opt in. Provide a clear opt-out mechanism at any time.

- [ ] **Logs are sanitized — PII and secrets are redacted before writing**
  *Inspect:* Logging call sites near user data fields.
  *Fail:* `tracing::debug!("Authenticating user: {:?}", user)` where `user` contains email, password hash, or tokens.
  *Fix:* Implement `Display` / `Debug` on user types that redact sensitive fields. Use structured logging fields with explicit field names so sensitive fields can be excluded at the log sink level.

- [ ] **No unauthorized surveillance, profiling, or data aggregation mechanisms**
  *Inspect:* Any background data collection, event tracking, or behavioral analysis system.
  *Fail:* Keystroke logging, screen capture, or location tracking without explicit user initiation and consent.
  *Fix:* Only collect data that the user knowingly provides or explicitly activates. Any data collection beyond this violates the Ethical Integrity Clause (§10.4).

---

## 11. Language-Specific Security Pitfalls

### Rust
- **`transmute` between types with different invariants** — `mem::transmute<u8, bool>()` can create invalid bool values, causing UB. Require a `// SAFETY:` comment proving bit-pattern validity.
- **`from_raw_parts` with wrong length** — `std::slice::from_raw_parts(ptr, len)` with an incorrect `len` is immediate UB. Assert against the allocation size.
- **Panics in library code** — `.unwrap()` on `None`/`Err` in a library propagates as an unrecoverable thread panic to the caller. See `rust_audit_sheet.md §5`.

### C++ (C++26)
- **Use-after-move** — After `std::move(val)`, `val` is in a valid but unspecified state. Reading it is a logic bug; reading a moved-from pointer is UB. Enable `-Wuse-after-move`.
- **Integer truncation in narrowing conversions** — `int count = static_cast<int>(size_t_value)` silently truncates on 64-bit systems when value > INT_MAX. Use `-Wconversion`.
- **`std::string::data()` invalidated by reallocation** — storing a pointer to `str.data()` and then modifying `str` is UB.

### TypeScript / JavaScript
- **`JSON.parse` on untrusted input without schema validation** — receives `any`; passes through the type system invisibly. See `typescript_audit_sheet.md §6`.
- **`eval()` with any external data** — remote code execution. No exceptions. Use `JSON.parse` for data, `Function` constructor only for sandboxed environments.
- **`document.cookie` without `HttpOnly` and `Secure` flags** — session cookies accessible via JavaScript (XSS pivot) and transmitted over HTTP.

### Python
- **`pickle.loads(untrusted_data)`** — arbitrary code execution. Never deserialize untrusted pickle data.
- **`yaml.load(data)` without `Loader=yaml.SafeLoader`** — executes arbitrary Python via YAML tags. Always use `yaml.safe_load(data)`.
- **`assert` used for security checks** — Python assertions are removed with the `-O` flag. Use explicit `if` checks for security conditions.
- **`str.format()` with attacker-controlled format string** — `"{obj.__class__.__bases__}".format(obj=obj)` can expose internal objects. Use f-strings with explicit variable names, never `format(attacker_string)`.

### C# / .NET
- **XML deserialization with `XmlSerializer` and type hints** — if `XmlInclude` or `TypeForwardedTo` is set broadly, gadget chains can achieve RCE. Restrict allowed types.
- **`BinaryFormatter` is permanently retired** — it is disabled by default in .NET 7+ and must never be re-enabled. Use `System.Text.Json` or Protobuf.
- **LINQ-to-SQL with string concatenation** — `context.Users.Where($"Name = '{input}'")`  is SQL injection. Always use parameterized EF queries.
- **`Thread.Abort()`** — deprecated; use `CancellationToken` for cooperative cancellation.

### Shell / DevOps
- **`eval "$user_input"`** — arbitrary command execution. See `shell_devops_audit_sheet.md §2`.
- **Unquoted variables in `rm -rf`** — `rm -rf $DIR` where `DIR` is empty becomes `rm -rf /`. See `shell_devops_audit_sheet.md §8`.
- **`curl | bash` without checksum verification** — supply chain attack vector. See `shell_devops_audit_sheet.md §8`.
- **Action version pinning with tags only** — `@v3` tags can be force-pushed. See `shell_devops_audit_sheet.md §5`.

---

*Signed: Zajfan Engineering Standard v2.0.0*
