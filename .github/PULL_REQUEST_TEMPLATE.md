## Summary

- What does this PR change, and why?
- Related issue (required for non-trivial changes): #

## Verification Checklist

- [ ] No `.rs`, `.c`, `.h`, `Cargo.toml`, or `Cargo.lock` files added under `compiler-stone/`, `runtime/`, `bootstrap/`, `pkg/`, `canon/`, or `opus/`
- [ ] Relevant `stone test` / `stone verify` / `stone check` suites pass locally
- [ ] Modified `.stone` files formatted with `stone fmt` and checked with `stone lint`
- [ ] If `compiler-stone/` or `runtime/` changed: verified double 3-way fixed point (`sh bootstrap/build-standalone.sh`) and refreshed IR seeds
