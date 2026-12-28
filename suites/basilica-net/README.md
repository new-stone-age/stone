# Basilica Net & Campanile Telemetry (`suites/basilica-net`)

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18

**Basilica** is a typed HTTP/1.1 router and application server written in Stone, paired with **Campanile**, an embedded SLO error-budget, latency-histogram, and circuit-breaker telemetry engine.

## Architecture

- **Pure `@sanctuary` Core**: The HTTP/1.1 wire parser (`parse_http_request`), path-parameter router (`match_route_template`), response serializer (`format_http_response`), Gregorian Computus liturgical calendar engine (`easter_sunday`, `feasts_json_for_year`), JSON/Prometheus formatters, and SLO basis-point arithmetic (`compute_availability_bps`, `compute_error_budget_remaining_bps`) are verified pure (`@sanctuary`) with zero IO or FFI dependencies.
- **Typed Capability Effects**: Network and time access are isolated behind Stone's `Net`, `Clock`, `Stdio`, and `Env` offices:
  - Production binds `entrust { LiveStdio, LiveClock, LiveEnv, LiveNet }` for real TCP socket serving.
  - Tests bind `entrust { LoopbackNet, FixedClock }` for 100% deterministic in-memory socket and timeline verification.
- **Demonstratio Static Proofs**: Key preconditions, postconditions, and divisors (status classification, basis-point formatting, SLO availability/error-budget bounds, Gregorian year bounds, and latency estimators) are statically proven at compile time, allowing runtime checks to be elided in native `-O3` builds.
- **Finite-State Model Checking (`verify`)**: The `campanile_circuit_breaker` BFS model exhaustively checks every reachable state of the `Closed -> Open -> HalfOpen -> Closed` (and `HalfOpen -> Open`) state machine to guarantee zero requests served while `Open`, single-probe isolation in `HalfOpen`, and exact request accounting (`total_requests == served + rejected`).

## HTTP/1.1 Endpoints

| Method | Path | Description |
| --- | --- | --- |
| `GET` | `/api/health` | JSON health report with SLO target, observed availability, remaining error budget, latency summary, and circuit-breaker status (bypasses circuit breaker). |
| `GET` | `/metrics` | Prometheus `0.0.4` text exposition metrics (`basilica_http_requests_total`, `basilica_http_request_duration_us_bucket`, `basilica_slo_availability_ratio`, `basilica_slo_error_budget_remaining_ratio`, `basilica_circuit_breaker_state`). |
| `GET` | `/api/v1/feasts/{year}` | Full Gregorian liturgical calendar for `1583..=4099` computed via Meeus/Jones/Butcher Computus. Supports `?feast=easter` filter. |
| `GET` | `/api/v1/notes/{id}` | Returns a stored parish note by integer ID (`200` or `404`). |
| `POST` | `/api/v1/notes` | Creates a new note (`201 Created`) using the request body and optional `X-Note-Title` header. |
| `GET` | `/api/v1/fault` | Returns `500 Internal Server Error` for deterministic SLO budget burn and circuit-breaker trip testing. |

## Commands

Run all commands from the repository root (`/home/bazzite/.t3/projects/stone`):

```bash
# 1. Type, ownership, effect, and Demonstratio static proof check
./target/release/stone check --prove suites/basilica-net/basilica.stone

# 2. Run unit, deterministic LoopbackNet/FixedClock, and property-based tests
./target/release/stone test suites/basilica-net/basilica.stone

# 3. Exhaustive BFS model check of the Campanile circuit breaker
./target/release/stone verify suites/basilica-net/basilica.stone

# 4. Compile to a native -O3 executable
./target/release/stone build --release suites/basilica-net/basilica.stone -o /tmp/stone_basilica

# 5a. Run the default 10,000-request full HTTP/1.1 parse+route+JSON+wire benchmark
/tmp/stone_basilica
/tmp/stone_basilica --bench 50000

# 5b. Run as a live TCP HTTP/1.1 server
/tmp/stone_basilica --serve 8080
/tmp/stone_basilica --serve 8080 --max-requests 10
```

## Verification & Native Performance Summary

- **Static Check & Proofs (`stone check --prove`)**: `0` errors, `132` static proofs proven, `0` disproven, `90` checks elidable.
- **Tests (`stone test`)**: `6 passed, 0 failed` (including 64 property-based trials and full `LoopbackNet` + `FixedClock` end-to-end TCP dispatch).
- **Model Check (`stone verify`)**: `1 verified, 0 violated` (`campanile_circuit_breaker`, `83` states explored).
- **Native Release Binary (`stone build --release`)**: `208,480` bytes (~204 KB), `47/64` runtime checks elided by Demonstratio.
- **Native Throughput & Memory**: ~`42,990 req/sec` (~`23.3 us/req`) for full HTTP/1.1 request parsing, path-parameter routing, Gregorian Computus / JSON rendering, Campanile histogram/SLO updates, and HTTP/1.1 wire response serialization, with flat bounded RSS memory (~`8.0 MB` across both 10,000 and 50,000 requests).
