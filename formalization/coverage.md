# First-party C++ coverage

Inventory at [9d03e11](https://github.com/wsollers/appsec-review-smoke-cpp/tree/9d03e11690b5fede190f47c0bbf88c0ddeb9a662):
18 non-test `.cpp` files, 15 `.h`/`.hpp` files and five C++ test programs.
The inventory counts each tracked first-party file once, not each build
target. `src/util.c` is C, not C++; its shared header is included below.
Vendored code, other languages, build scripts and deployments are not C++ units.

**10 of 18 implementation files and 3 of 15 headers have partial models.**
No whole file or executable is certified. Partial means only the listed
observations are modeled. Unsupported means no model of that operation or
external boundary. Excluded means outside this ordinary functional study.
Tests are not independent implementations and were not used as proof oracles.

The [component laws](components.md) were committed at `ead7bfcc6d56fbe08265ecc7e8ea6a6c38ec4c21`
before translation. This expansion was open-book, not blind. The
[source check](check-sources.sh) pins the precise implementation and
specification excerpts, not entire files. Moved lines require review.
The [Actions workflow](../.github/workflows/formalization.yml) is the
build oracle; use the run for the exact revision under review. The
[declaration list](LEAN/Components.lean) makes missing proofs a build
error. Passing Lean checks establishes statements about these manually
written models, not equivalence to compiled C++.

## What the proofs say

| Law | Evidence and interpretation |
| --- | --- |
| A | [Albums](LEAN/Albums.lean): `chunks` recovers the concatenated read spans. `traversal` relates the append loop to an ordered map; `single`, `contents` and `sharedLocation` cover singleton agreement, cardinality, both representations and [GPS recovery](LEAN/Photo.lean). `encodedSpace` proves the arithmetic of a four-character block per three bytes plus one extra slot. |
| B | `Albums.linked` ties the first saved photo to the patch ID and 201 result. `capturedLocation` composes a JPEG upload, storage assumption and the original GPS theorem. |
| C | [Camera](LEAN/Camera.lean): `consecutive` gives a last-supplied-value law for two updates. `unchanged`, `stable`, `moveOnly` and `synchronized` check identity, idempotence, vector order, field preservation and agreement of the two output projections. |
| D | [Services](LEAN/Services.lean): `statusAndContent`, `typed`, `untyped` and `jsonAdaptersAgree` describe successful response forwarding. A camera API reply passes its type through, even if empty. The shared adapters default to JSON; save/download replies can select a caller-supplied type. |
| E | `Services.emptyQuery`, `ordered`, `separators` and `rendered` relate a first-field flag loop to ordered fields and the final joined string. Order means the parameter container's iteration order, not the original wire order. |
| F | [Words](LEAN/Words.lean): `fits`, `roundTrip`, `readers` and `crossRead` prove range, big-endian recovery, agreement between consumers and reversed little-endian recovery, universally over finite words and octets. |
| G | [Cache](LEAN/Cache.lean): `afterPut`, `counted`, `afterEvict`, `repeated` and `storeThenEvict` prove lookup, count, preservation, idempotence and composition laws. Empty and absent values both yield zero observed bytes, but an empty entry still counts if removed. |
| H | `Smoke.exitStatus` in [Cache](LEAN/Cache.lean) characterizes both possible process results by the sign of the service return value. |

## Per-file map

Paths are relative to the repository root; numbers refer to the baseline.
Letters refer to the evidence above. Headers marked partial name interfaces
or data reflected in a model, not additional independent proofs.

| File | Status | Observation or reason |
| --- | --- | --- |
| `app/src/api.cpp` | Partial | A, D: 60-63 single vs collection, 69-70 response; no endpoint execution. |
| `app/src/collection.cpp` | Partial | A: 24, 28, 55, 59-61 completed reads and ordered append; no archive processing. |
| `app/src/economy.cpp` | Partial | D: 188-192 success relay only; payments and receipts excluded. |
| `app/src/economy.hpp` | Excluded | Checkout and receipt interfaces, not the internal relay. |
| `app/src/economy_test.cpp` | Excluded | Test program. |
| `app/src/game_services.cpp` | Partial | A, B, D, E: 50-60 query, 89-93 reply, 196, 214, 224, 227, 229, 234-235 capture. No dispatch or persistence. |
| `app/src/game_services.hpp` | Unsupported | Registration declaration, not modeled as route execution. |
| `app/src/matchmaking.cpp` | Partial | D, E: 69-79 query and 108-112 success relay; no tickets or webhooks. |
| `app/src/matchmaking.hpp` | Excluded | Ticket, webhook and registration interfaces. |
| `app/src/matchmaking_test.cpp` | Excluded | Test program. |
| `app/src/media.cpp` | Partial | A and original P1-P3: 19-23 capacity, 27-30 coordinates, 32 and 55 field selection. No codec or parser. |
| `app/src/media.hpp` | Partial | A: 18-20 successful value interfaces only. |
| `app/src/media_test.cpp` | Excluded | Test program. |
| `app/src/save_crash.cpp` | Partial | D-F: 53-63 query, 140-152 integer expressions, 180-182, 193-197, 350, 449 reply types; no file formats or diagnostics. |
| `app/src/save_crash.hpp` | Excluded | Container and diagnostic interfaces, not numeric helpers. |
| `app/src/save_crash_test.cpp` | Excluded | Test program. |
| `gameserver/src/udp_protocol.hpp` | Partial | F: 47-59 unsigned four-byte arithmetic only; no packet or ticket operations. |
| `gameserver/src/udp_protocol_test.cpp` | Excluded | Test program. |
| `gameserver/src/udp_server.cpp` | Partial | C: 301-306 view fields, 529-535 updates, 540-543 and 560-563 output projections. No sockets, sessions or diagnostics. |
| `src/archive.cpp` | Excluded | Archive and filesystem operations. |
| `src/archive.h` | Excluded | Archive interfaces. |
| `src/auth.cpp` | Excluded | Authentication. |
| `src/auth.h` | Excluded | Authentication interfaces. |
| `src/cache.h` | Excluded | Session interface, not `BlobCache`. |
| `src/codec.cpp` | Excluded | Parsers, filtering and low-level decoding. |
| `src/codec.h` | Excluded | Codec interfaces. |
| `src/main.cpp` | Partial | H: 17 process result only; no initialization, argument conversion or calls. |
| `src/protocol.cpp` | Excluded | Buffer framing and wire-header processing. |
| `src/protocol.h` | Excluded | Framing interfaces. |
| `src/request.cpp` | Excluded | Request processing and external operations. |
| `src/request.h` | Unsupported | `serve_once` result supplied to H; no service semantics. |
| `src/session.cpp` | Excluded | Session lifecycle. |
| `src/store.cpp` | Partial | G: 38-64 sequential owned values only; no concurrency, raw views, policies, endpoints, metric serialization or ring sampling. |
| `src/store.h` | Partial | G: 26-37, 44 abstract value and map interface only. |
| `src/synthetic.cpp` | Excluded | Synthetic analysis fixture. |
| `src/util.h` | Excluded | C helper interface. |
| `src/worker.cpp` | Unsupported | Audit and OS process data collection. |
| `src/worker.h` | Unsupported | Worker interface. |

## Correspondence limits

* A-B assume complete reads in traversal order, a successful opaque JPEG
  operation, a left inverse for the external encoding when decoding is
  claimed, and storage that supplies an ID and preserves the GPS field.
  `design.md:93-96` also specifies archive order. No assertion about transaction
  atomicity, database ordering, codec internals or resource limits follows.
* C-E assume already interpreted optional fields, an empty string for an
  absent preset, and copying of values without numeric changes. The model
  represents only the four view components, not surrounding objects or time.
  Body and encoded name/value strings are opaque. Separators are structural,
  not a proof about escaping, parsing, routing or actual HTTP behavior.
* F interprets disjoint shifted lanes as base-256 weights and low-byte casts
  as remainders. It assumes four available octets and the usual unsigned
  arithmetic interpretation. No buffer, endian-dependent object layout or
  C++ operational semantics are formalized.
* G-H assume serialized operations, distinct map keys, prefix comparison on
  string keys matching the modeled `startsWith`, and representable sizes.
  Lookup observes bytes, not addresses or lifetimes. H starts after the
  service returns. Native correspondence remains unverified throughout.
