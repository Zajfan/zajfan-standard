# Shell & DevOps Hand-Audit Sheet
**Version:** 2.0.0
**Reference:** Zajfan Engineering Standard §1 (Repo Topology), §8 (Tooling as Law), §10 (Security & Supply Chain)
**Target Systems:** Build scripts (`build.sh`), CI/CD workflows (GitHub Actions / GitLab CI), Dockerfiles, Terraform, deployment automation

Each check item lists what to grep for or observe, the failure signal, and the corrective action.
Pass = no instances violate the rule. Fail = at least one instance must be fixed before merge.

---

## 1. Bash Script Robustness

- [ ] **Every script begins with the strict-mode header**
  *Grep:* First 5 lines of each `.sh` file — verify all three flags are present.
  *Fail:* Script missing `set -euo pipefail` — silent failures on unset variables or failed sub-commands propagate invisibly.
  *Fix:*
  ```bash
  #!/usr/bin/env bash
  set -euo pipefail
  IFS=$'\n\t'
  ```
  `-e` aborts on any non-zero exit; `-u` aborts on unset variables; `-o pipefail` fails on any step in a pipeline; `IFS` prevents word-splitting on spaces.

- [ ] **All variable expansions are double-quoted**
  *Grep:* `$VARIABLE`, `$@`, `$*` without surrounding double quotes (outside of `[[ ]]` arithmetic).
  *Fail:* `cp $SOURCE_DIR/file $DEST_DIR` — if either path contains spaces, the command is split incorrectly.
  *Fix:* `cp "$SOURCE_DIR/file" "$DEST_DIR"` — always quote; unquoted variables are word-split and glob-expanded.

- [ ] **`cd` is guarded against failure**
  *Grep:* Bare `cd ` calls without `|| exit` or `|| die`.
  *Fail:* `cd "$BUILD_DIR"` — if the directory doesn't exist, the script continues in the wrong directory, potentially corrupting the filesystem.
  *Fix:* `cd "$BUILD_DIR" || { echo "[error] Cannot cd to $BUILD_DIR" >&2; exit 1; }`

- [ ] **All logic is in named functions; `main` is called at the bottom**
  *Inspect:* Script structure — verify there is a `main()` function called at the end, not code at the top level.
  *Fail:* 300 lines of sequential logic at top-level scope — hard to test, impossible to source without side effects.
  *Fix:*
  ```bash
  build_artifacts() { ... }
  run_tests()       { ... }
  deploy()          { ... }

  main() {
    build_artifacts
    run_tests
    deploy
  }

  main "$@"
  ```

- [ ] **Function-local variables are declared with `local`**
  *Grep:* Variable assignments inside function bodies without `local` or `readonly`.
  *Fail:* `process_file() { output="$1.out"; ... }` — `output` leaks into global scope; can collide with caller variables.
  *Fix:* `process_file() { local output="$1.out"; ... }`

- [ ] **Constants are declared with `readonly`**
  *Grep:* All-uppercase variable names assigned at the top of a script without `readonly`.
  *Fail:* `MAX_RETRIES=5` at the top of a script — can be accidentally overwritten inside a function.
  *Fix:* `readonly MAX_RETRIES=5` — assignment after this line is a runtime error.

---

## 2. Variable & Parameter Safety

- [ ] **`${VAR:-default}` used to safely default optional parameters**
  *Grep:* Conditional `if [ -z "$VAR" ]` blocks setting a default value.
  *Fail:* `if [ -z "$ENVIRONMENT" ]; then ENVIRONMENT="production"; fi` — verbose; also not set before first use.
  *Fix:* `readonly ENVIRONMENT="${ENVIRONMENT:-production}"` — inline default, single line.

- [ ] **`${VAR:?error message}` used to assert required variables are set**
  *Grep:* Scripts that use `$DEPLOY_KEY`, `$AWS_SECRET`, or similar critical variables without checking they are set.
  *Fail:* `aws s3 cp artifact.zip "s3://$BUCKET_NAME/"` — if `$BUCKET_NAME` is unset, `set -u` aborts with a confusing error.
  *Fix:* `readonly BUCKET_NAME="${BUCKET_NAME:?BUCKET_NAME must be set in environment}"` — explicit, human-readable failure.

- [ ] **Arrays are iterated with `"${array[@]}"`, never `${array[*]}`**
  *Grep:* `for item in ${array[*]}` or `${array[*]}` in loops.
  *Fail:* `for file in ${files[*]}` — word-splits on spaces in filenames; globbing may expand unexpectedly.
  *Fix:* `for file in "${files[@]}"` — each array element is a separate quoted word.

- [ ] **`eval` with any user-supplied or external data is prohibited**
  *Grep:* `eval ` in all shell scripts.
  *Fail:* `eval "$user_input"` — command injection; allows arbitrary code execution from external data.
  *Fix:* Never use `eval` with external data. If dynamic function dispatch is needed, use a `case` statement or an associative array of function names validated against a whitelist.

- [ ] **Integer validation uses `[[ $n =~ ^[0-9]+$ ]]` before arithmetic**
  *Grep:* `$(( $VARIABLE ... ))` and arithmetic operations on variables from environment or user input without validation.
  *Fail:* `echo $(( $TIMEOUT * 1000 ))` where `$TIMEOUT` could be an empty string or contain non-numeric characters.
  *Fix:* `[[ "$TIMEOUT" =~ ^[0-9]+$ ]] || { echo "[error] TIMEOUT must be an integer" >&2; exit 1; }`

---

## 3. Error Handling & Resource Safety

- [ ] **`trap` used to guarantee cleanup on exit**
  *Grep:* Scripts that create temp directories or temp files without a `trap ... EXIT` handler.
  *Fail:* `TMP=$(mktemp -d)` created at the top of a script with no cleanup — leaked on error.
  *Fix:*
  ```bash
  TMP=$(mktemp -d)
  trap 'rm -rf "$TMP"' EXIT
  ```
  `trap ... EXIT` fires on normal exit, `exit N`, and `set -e` aborts.

- [ ] **External tool availability verified before use with `command -v`**
  *Grep:* Scripts using non-standard tools (`jq`, `yq`, `cargo`, `aws`, `gh`) without checking availability.
  *Fail:* `jq '.version' package.json` — if `jq` is missing, the error message is `jq: command not found`, which is uninformative at 3 AM.
  *Fix:*
  ```bash
  command -v jq >/dev/null 2>&1 || { echo "[error] jq is required but not installed" >&2; exit 1; }
  ```

- [ ] **Long-running external commands are wrapped with `timeout`**
  *Grep:* `curl `, `wget `, `git clone `, `docker build ` without a preceding `timeout` wrapper.
  *Fail:* `curl "$ENDPOINT"` with no timeout — hangs indefinitely on a non-responsive server; blocks CI for hours.
  *Fix:* `timeout 30 curl --fail --silent "$ENDPOINT"` — fails after 30 seconds with a non-zero exit code.

- [ ] **`set -x` tracing is in debug mode only, gated behind a flag**
  *Grep:* Unconditional `set -x` at the top of scripts.
  *Fail:* `set -x` permanently enabled — secrets and tokens are printed in plain text to CI logs.
  *Fix:* `[[ "${TRACE:-0}" == "1" ]] && set -x` — only enabled when `TRACE=1` is explicitly set by the caller.

---

## 4. Shellcheck Compliance

- [ ] **`shellcheck` passes with zero warnings on all scripts**
  *Command:* `shellcheck scripts/*.sh` or `find . -name "*.sh" | xargs shellcheck`
  *Fail:* Any shellcheck warning present.
  *Fix:* Resolve all warnings. Suppress with `# shellcheck disable=SC2XXX` only with an inline comment explaining why: `# shellcheck disable=SC2016  # single quotes intentional — not expanding $VAR`.

- [ ] **Scripts use `/usr/bin/env bash`, not `/bin/bash`**
  *Grep:* `#!/bin/bash` shebangs.
  *Fail:* `#!/bin/bash` — hardcoded path; fails on macOS (Homebrew bash at `/usr/local/bin/bash`) and NixOS.
  *Fix:* `#!/usr/bin/env bash` — PATH lookup finds the correct interpreter.

---

## 5. CI/CD Workflow Discipline (GitHub Actions / GitLab CI)

- [ ] **Action versions are pinned to a full commit SHA, not a tag**
  *Grep:* `uses: actions/checkout@v4` or any `@vX` tag reference in workflow files.
  *Fail:* `uses: actions/checkout@v4` — a tag can be force-pushed to a different commit; a supply-chain attack can inject malicious code.
  *Fix:* `uses: actions/checkout@11bd71901bbe5b1630ceea73d27597364c9af683  # v4.2.2` — pinned SHA, tag in comment for readability.

- [ ] **Secrets are accessed only via `${{ secrets.NAME }}` — never hardcoded or echoed**
  *Grep:* `echo ${{ secrets.` and hardcoded API keys or tokens in workflow YAML.
  *Fail:* `echo "Token: ${{ secrets.DEPLOY_TOKEN }}"` in a step — exposes the secret in CI logs.
  *Fix:* Never echo secrets. Pass them as environment variables to steps: `env: TOKEN: ${{ secrets.DEPLOY_TOKEN }}`, then reference `$TOKEN` inside the step.

- [ ] **Workflow permissions are explicitly minimized**
  *Check:* Workflow files — verify `permissions:` block is present and specifies only the required scopes.
  *Fail:* No `permissions:` block — defaults to broad `read-all` or `write-all` depending on repository settings.
  *Fix:*
  ```yaml
  permissions:
    contents: read
    packages: write  # only if publishing packages
  ```

- [ ] **Dependency caches are keyed on the lockfile hash**
  *Grep:* `actions/cache` steps — verify `key:` includes a hash of `Cargo.lock`, `pnpm-lock.yaml`, or equivalent.
  *Fail:* `key: ${{ runner.os }}-cargo` — cache never invalidates when dependencies change.
  *Fix:* `key: ${{ runner.os }}-cargo-${{ hashFiles('**/Cargo.lock') }}` — new cache on every lockfile change.

- [ ] **CI fails fast on the first matrix entry failure (no silent parallel degradation)**
  *Check:* Workflow matrix jobs — verify `fail-fast: true` (or the default is acceptable and documented).
  *Fail:* `strategy: { fail-fast: false, matrix: ... }` with no explanation — a failed build on Windows continues to run Linux and macOS jobs, burning runner minutes.
  *Fix:* Use `fail-fast: true` (default) unless cross-platform reporting is explicitly needed. Document: `fail-fast: false  # collect failures across all platforms before aborting`.

- [ ] **`GITHUB_TOKEN` permissions are scoped to minimum required for each workflow**
  *Inspect:* Workflows that write issues, PRs, releases, or packages — verify `permissions:` matches exactly.
  *Fail:* A test workflow with `contents: write` — not needed for running tests; exploitable if the workflow is compromised.
  *Fix:* Audit each workflow individually. Grant `write` only to the specific scope needed (e.g., `pull-requests: write` for PR comment bots).

---

## 6. Docker & Container Discipline (§10)

- [ ] **Multi-stage builds separate the build environment from the runtime image**
  *Inspect:* All `Dockerfile` files — verify at least two `FROM` stages.
  *Fail:* `FROM rust:latest` for the final image — ships the full Rust toolchain (3+ GB) to production.
  *Fix:*
  ```dockerfile
  FROM rust:1.82 AS builder
  WORKDIR /app
  COPY . .
  RUN cargo build --release

  FROM debian:bookworm-slim AS runtime
  COPY --from=builder /app/target/release/my-app /usr/local/bin/
  ```

- [ ] **Base images are pinned to a digest, not a floating tag**
  *Grep:* `FROM` lines using `:latest` or `:1.82` without a `@sha256:` digest.
  *Fail:* `FROM debian:bookworm-slim` — the tag can point to a different image after a re-pull; builds are not reproducible.
  *Fix:* `FROM debian:bookworm-slim@sha256:ab1234...` — immutable; pinned to a specific image layer.

- [ ] **Containers run as a non-root user**
  *Grep:* `Dockerfile` files without `USER` instruction before `ENTRYPOINT`.
  *Fail:* No `USER` instruction — container process runs as `root`; a container escape is a full host compromise.
  *Fix:*
  ```dockerfile
  RUN addgroup --system appgroup && adduser --system --ingroup appgroup appuser
  USER appuser
  ```

- [ ] **Secrets are never baked into the image (no ENV secrets, no ARG secrets)**
  *Grep:* `ENV API_KEY=`, `ARG TOKEN=`, and any secret-looking strings in Dockerfiles.
  *Fail:* `ENV DATABASE_URL=postgres://user:password@host/db` — the secret is visible in `docker inspect` and all image layers.
  *Fix:* Inject secrets at runtime via environment variables: `docker run -e DATABASE_URL="$DATABASE_URL" ...`. Use Docker secrets or a secrets manager for production.

- [ ] **`.dockerignore` excludes build artifacts, secrets, and development files**
  *Check:* `.dockerignore` exists and contains entries for `target/`, `node_modules/`, `.env`, `.git`, `*.pem`, `*.key`.
  *Fail:* No `.dockerignore` — `COPY . .` sends the entire repo including `.env` files and build artifacts into the build context.
  *Fix:* Create `.dockerignore` with at minimum:
  ```
  .git
  .env
  .env.*
  target/
  node_modules/
  *.pem
  *.key
  ```

- [ ] **`HEALTHCHECK` instruction is defined in production service images**
  *Grep:* Dockerfiles for services without a `HEALTHCHECK` instruction.
  *Fail:* No `HEALTHCHECK` — container orchestrators (Kubernetes, Compose) cannot distinguish a started-but-broken container from a healthy one.
  *Fix:* `HEALTHCHECK --interval=30s --timeout=5s --retries=3 CMD curl -sf http://localhost:8080/health || exit 1`

---

## 7. Infrastructure as Code (Terraform)

- [ ] **Provider versions are pinned with `~>` (pessimistic constraint)**
  *Grep:* `terraform { required_providers { ... } }` blocks — verify `version = "~> X.Y"` constraints.
  *Fail:* `version = ">= 5.0"` — a future `6.0` provider with breaking changes may be pulled automatically.
  *Fix:* `version = "~> 5.70"` — allows patch updates only within the minor version; breaking major changes are blocked.

- [ ] **`terraform validate` and `tflint` pass with zero errors in CI**
  *Command:* `terraform validate && tflint --recursive`
  *Fail:* Terraform syntax errors or tflint findings not caught before `plan`/`apply`.
  *Fix:* Add both as a pre-plan CI step. `tflint` catches deprecated resources, misconfigured rules, and best-practice violations that `validate` misses.

- [ ] **No secrets or sensitive values in `.tf` files — always via variables + secret store**
  *Grep:* `password =`, `api_key =`, `secret =`, `token =` in `.tf` files with inline string values.
  *Fail:* `password = "mypassword"` in a resource block — committed to git; visible to anyone with repo access.
  *Fix:* Use `variable "db_password" { sensitive = true }` and source the value from Vault, AWS Secrets Manager, or `TF_VAR_db_password` in CI.

- [ ] **Terraform state uses a remote backend with locking**
  *Check:* Every workspace `main.tf` or `backend.tf` — verify a remote backend (`s3`, `gcs`, `azurerm`, `terraform cloud`) is configured.
  *Fail:* No `backend` block — state stored locally; two engineers applying simultaneously corrupt the state file.
  *Fix:* Configure `backend "s3" { ... dynamodb_table = "terraform-locks" }` or the equivalent cloud-specific backend with locking.

- [ ] **`terraform plan` output is reviewed before `terraform apply` in CI**
  *Inspect:* CI workflow for Terraform — verify `plan` runs first and its output is accessible before `apply`.
  *Fail:* `terraform apply -auto-approve` on merge to main with no plan review step.
  *Fix:* In CI: run `plan` on PR (post output as a PR comment), then `apply` only after the PR is merged — never `apply` without a visible plan.

---

## 8. Security & Hardening (§10)

- [ ] **No `chmod 777` or world-writable permissions**
  *Grep:* `chmod 777`, `chmod a+w`, `chmod o+w` in scripts, Dockerfiles, and IaC.
  *Fail:* `chmod 777 /app/uploads` — any process on the system can write to the directory.
  *Fix:* Use the minimum required permissions: `chmod 755` for directories, `chmod 644` for files, `chmod 600` for secrets.

- [ ] **No `curl | bash` patterns — always download, verify, then execute**
  *Grep:* `curl.*| bash`, `curl.*| sh`, `wget.*| bash` in scripts.
  *Fail:* `curl https://install.example.com/script.sh | bash` — if the CDN is compromised, arbitrary code runs with the script's privileges.
  *Fix:*
  ```bash
  curl -fsSL https://install.example.com/script.sh -o /tmp/install.sh
  sha256sum --check /tmp/install.sha256  # verify against a pinned checksum
  bash /tmp/install.sh
  ```

- [ ] **`umask 077` set at the top of scripts that create sensitive files**
  *Grep:* Scripts that write key files, certificates, or secrets — verify `umask 077` is set before the write.
  *Fail:* Script writes `private_key.pem` with the default umask (`022`) — group and world can read the key.
  *Fix:* `umask 077` before any file creation — only the owner can read or write newly created files.

- [ ] **`rm -rf` is never used with an unvalidated variable as the path**
  *Grep:* `rm -rf "$VARIABLE"` and `rm -rf "${VARIABLE}"` — verify the variable is validated to be a known safe path.
  *Fail:* `rm -rf "$OUTPUT_DIR"` where `OUTPUT_DIR` could be empty — `rm -rf ""` does nothing, but `rm -rf "$EMPTY/"` becomes `rm -rf /`.
  *Fix:*
  ```bash
  [[ -n "$OUTPUT_DIR" ]] || { echo "[error] OUTPUT_DIR is empty" >&2; exit 1; }
  [[ "$OUTPUT_DIR" != "/" ]] || { echo "[error] refusing to rm root" >&2; exit 1; }
  rm -rf "$OUTPUT_DIR"
  ```

- [ ] **Exit codes follow POSIX convention**
  *Inspect:* `exit` calls throughout scripts.
  *Fail:* `exit 2` for a general error; `exit 1` for a usage error — reversed from convention.
  *Fix:* `exit 0` = success; `exit 1` = general error; `exit 2` = misuse of shell command. Document any non-standard exit code with a comment.

---

## 9. Logging & Observability

- [ ] **A structured logging function is defined and used consistently**
  *Grep:* `echo "..."` for informational messages — verify a consistent format is used throughout.
  *Fail:* Mix of `echo "Starting..."`, `echo "[INFO] Starting..."`, and `echo "step 1"` — no parseable structure.
  *Fix:*
  ```bash
  log_info()  { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] [INFO]  $*"; }
  log_warn()  { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] [WARN]  $*" >&2; }
  log_error() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] [ERROR] $*" >&2; }
  ```

- [ ] **All warning and error messages go to stderr (`>&2`)**
  *Grep:* `echo "error` and `echo "warn` without `>&2`.
  *Fail:* `echo "Build failed: $reason"` to stdout — log aggregators and callers that capture stdout get error messages in the wrong stream.
  *Fix:* `echo "[error] Build failed: $reason" >&2` — errors to stderr; stdout stays clean for data output.

- [ ] **Script duration is logged for performance monitoring**
  *Inspect:* Long-running build and deploy scripts — verify they log start time and elapsed duration.
  *Fail:* No timing information; CI regressions (a 5-minute build that now takes 25 minutes) are invisible.
  *Fix:*
  ```bash
  readonly SCRIPT_START=$(date +%s)
  ...
  readonly ELAPSED=$(( $(date +%s) - SCRIPT_START ))
  log_info "Completed in ${ELAPSED}s"
  ```

---

*Signed: Zajfan Engineering Standard v2.0.0*
