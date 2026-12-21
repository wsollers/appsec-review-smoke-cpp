# Photo coordinate presentation in Lean

This pilot asks one question: assuming successful conversion of a supplied
pair of whole degrees, does the modeled photo field preserve both values in
the specified positions and distinguish a missing pair? It is not a
formalization of the whole application.

The [requirements](requirements.md) and [relational contract](LEAN/Spec.lean)
were frozen in `1c4a4d53982b652914db6df66df1f2bea3478209` before comparison.
The [role prompts](prompts.md) describe how to repeat the study. A separate
translation context received only the C++ projection task, not the expected
outputs. The integrator wrote the contract, inspected the translation and
assessed the proofs: **not a blind end-to-end evaluation**. No supplied
examples were used as evidence.

## Source correspondence

At [56b7c83, media.cpp](https://github.com/wsollers/appsec-review-smoke-cpp/blob/56b7c831cb900071245e6b87f8e67739605d6ceb/app/src/media.cpp#L27-L55):

| Lines | [Model](LEAN/Projection.lean) | Assumption |
| --- | --- | --- |
| 27-28 | `coordinates`, both strings empty | Empty strings stand for omitted components; `nullptr` constructs JSON null. |
| 29-30 | `GPS.pair`, callback arguments in source order with limits 90 and 180 | Successful conversion preserves each intended integer; the initializer constructs an ordered array. |
| 32, 55 | `photoGPS` returns its argument | Observe only the `gps` member of a successfully produced object. |

Composition passes the result of `coordinates` as the `gps` argument by
assumption; no caller is verified. [The bridge](LEAN/Photo.lean) names
conversion assumptions in `Represents` and interprets null and pairs with
`render`. The interface is total for convenience; there is no claim for
partial pairs, conversion errors or other out-of-domain inputs.

## Reading the evidence

| Obligation | Declaration to inspect |
| --- | --- |
| P1, P2 | `presentation` proves the contract's null or length-and-index conditions for every represented input. |
| P3 | `recovery` derives a left inverse from the contract; `noCollision` applies it to two modeled outputs. |
| Non-vacuity | `representable` constructs callback witnesses for every abstract input, not actual parser executions. |
| Negative control | [swapRejected](counterexamples/AxisSwap.lean) checks that the frozen contract rejects an intentionally reversed pair. This is not an observed C++ discrepancy. |

The implications do not require numerical bounds, so they also cover
both inclusive endpoints. This does not extend the interpretation beyond
the [admitted domain](requirements.md).

[GitHub Actions](../.github/workflows/formalization.yml) is the only Lean
oracle. On pushes to `main`, pull requests and manual dispatch it checks
the cited excerpts for drift, builds the library with the pinned toolchain
and two Lean threads, replays it with `leanchecker`, then checks the
negative control and prints proof dependencies. For drift, re-examine the
mapping before updating any excerpt digest. Unchanged excerpts cannot
rule out changes elsewhere. Inspect the exact commit's logs; a green run
alone establishes neither the source mapping nor native C++ correctness.
