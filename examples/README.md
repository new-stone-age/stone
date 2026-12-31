# Stone by Example (`examples/`)

Twelve short, self-contained, runnable programs covering everyday Stone `0.2.0` syntax, standard library APIs, safety guarantees, effects, verification, parallelism, and C FFI.

Run or test any example directly:

```sh
./bootstrap/bin/stone run examples/01_hello_and_basics.stone
./bootstrap/bin/stone test examples/01_hello_and_basics.stone
./bootstrap/bin/stone verify examples/11_model_checking_verify.stone
```

| # | File | Topics |
|---|---|---|
| 01 | [`01_hello_and_basics.stone`](01_hello_and_basics.stone) | Variables, primitives, string interpolation, `if`/`while`/`for`, `test` |
| 02 | [`02_structs_enums_match.stone`](02_structs_enums_match.stone) | Structs, `impl`, `mut` call-site params, `Add`/`Sub`, enums, exhaustive `match`, tuples |
| 03 | [`03_collections_vec_map.stone`](03_collections_vec_map.stone) | `Vec<T>`, `Map<K, V>`, `Bytes`, `Option<T>`, `let .Some(...) else`, `must_use` |
| 04 | [`04_errors_and_results.stone`](04_errors_and_results.stone) | Typed `fails { E }`, `fail`, `try`/`catch`, `??` fallback, `Result<T, E>` |
| 05 | [`05_files_and_cli.stone`](05_files_and_cli.stone) | `Fs`, `Env`, `Stdio`, and zero-disk-write testing with `MemFs` |
| 06 | [`06_json_parsing.stone`](06_json_parsing.stone) | `Json.decode` / `Json.encode`, strict validation, exact 64-bit integers |
| 07 | [`07_http_routing.stone`](07_http_routing.stone) | Pure `@sanctuary` HTTP/1.1 request parsing, routing, and wire formatting |
| 08 | [`08_proofs_and_sanctuary.stone`](08_proofs_and_sanctuary.stone) | `@sanctuary`, `Demonstratio` `requires` proof elision, `ensures`, `.wrapping_*` |
| 09 | [`09_offices_and_mocking.stone`](09_offices_and_mocking.stone) | Custom `office` / `steward`, `needs`, `entrust`, `MemFs` + `FixedClock` |
| 10 | [`10_algebraic_effects.stone`](10_algebraic_effects.stone) | `effect` / `perform` / `handle ... with`: 0-shot abort & multi-shot backtracking |
| 11 | [`11_model_checking_verify.stone`](11_model_checking_verify.stone) | Built-in exhaustive BFS `verify` model checking (`stone verify`) |
| 12 | [`12_concurrency_and_ffi.stone`](12_concurrency_and_ffi.stone) | Structured `Parallel.reduce_i64` & `extern "C"` FFI gated by `Unsafe` |

Also browse the styled web version with a full Syntax Quick-Reference table at [**`https://new-stone-age.github.io/stone/examples.html`**](https://new-stone-age.github.io/stone/examples.html) ([`site/examples.html`](../site/examples.html)), or read [`docs/LANGUAGE_SPEC.md`](../docs/LANGUAGE_SPEC.md) and [`SKILL.md`](../SKILL.md).
