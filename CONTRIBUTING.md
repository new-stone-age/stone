# Contributing to Stone

Thank you for your interest in **Stone**.

Stone is currently maintained by a small core team with strict architecture and verification invariants. To keep reviews fast and avoid wasted work, please read these lightweight guidelines before opening a pull request.

## Before You Start

- **Small fixes are always welcome:** typos, documentation improvements, test cases, bug reproductions, and small scoped bug fixes can be submitted directly as a pull request.
- **Open an issue first for larger changes:** before writing a new compiler pass, runtime change, language feature, or package, open an issue describing the problem and proposed design. Unsolicited large architectural PRs may be closed to keep the compiler and runtime cohesive.
- **No obligation to merge:** Stone prioritizes a lean, predictable, self-hosted codebase over feature count.

## Hard Repository Invariants (Enforced by CI)

1. **Zero Rust & Zero C in core directories:** never add `.rs`, `.c`, `.h`, `Cargo.toml`, or `Cargo.lock` files under `compiler-stone/`, `runtime/`, `bootstrap/`, `pkg/`, `canon/`, or `opus/`.
2. **Double 3-way bit-for-bit LLVM 23 fixed point:** any change under `compiler-stone/` or `runtime/` must converge with `0 B` diff (`seed.ll == stage2.ll == stage3.ll` and `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`), and all 5 IR seeds under `bootstrap/` must be refreshed.
3. **Honest cryptographic disclosure:** never claim FIPS certification or third-party cryptographic audit completion (`SECURITY.md`).

## Local Verification Before Opening a PR

```sh
# 1. Bootstrap (zero Rust, zero C)
sh bootstrap/build-standalone.sh

# 2. Core regression suites & formal BFS models
for t in tests/stone/*.stone; do ./bootstrap/bin/stone test "$t"; done
./bootstrap/bin/stone verify tests/stone/verify_models.stone

# 3. Package & canon tests (for any module you touch)
./bootstrap/bin/stone test pkg/<module>/<module>.stone

# 4. Format and lint modified .stone files
./bootstrap/bin/stone fmt path/to/file.stone
./bootstrap/bin/stone lint path/to/file.stone
```

If you modify `compiler-stone/` or `runtime/`, also run:

```sh
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py
```

## Security Issues

Please do **not** open a public issue for security vulnerabilities. Follow the reporting instructions in [`SECURITY.md`](SECURITY.md).

## License

By contributing to Stone, you agree that your contributions will be licensed under the MIT License ([`LICENSE`](LICENSE)).
