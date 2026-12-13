# Shared cryptography for WebCPP

Research checkpoint, 13 December 2026. Resume the design discussion at
[the import lifetime decision](#next-decision). The owner has agreed to a direction for
sequential AEAD. The last question concerns where to express a backend guarantee.
The project has not reviewed an OpenSpec change for this work. No library implementation
has started. The code under [probes](probes/) records experiments only.

## Reading order

1. [Decision record](decisions.md) separates agreed design, preferences, excluded options and
   outstanding work. It includes the proposed C++20 surface and integration constraints.
2. [Protocol evidence](protocols.md) compares the state that each protocol actually needs,
   including BOLT 8 rotation, use limits, transcript hashing and the SecretStream boundary.
3. [Import experiments](experiments.md) and [diagnostic sources and results](probes/)
   explain why an apparently successful initialization can import the wrong key.
4. [The project rules](../../../../CONTRIBUTING.md) and
   [crypto proposals](../../openspec/changes/) govern the future change. In particular, review
   [backend-concepts D5 and D9](../../openspec/changes/backend-concepts/design.md),
   [browser-backend](../../openspec/changes/browser-backend/design.md) and
   [HPKE](../../openspec/changes/hpke/design.md) before changing an engine contract.

## Next decision

**Should synchronous `init` always finish reading its input before returning, with an
optional lifetime declaration on the exact asynchronous import step?**

The owner agreed to a per-operation lifetime contract with a conservative default. The following
placement is the latest recommendation, pending confirmation. It needs no new trait template.

- For the synchronous engines, document that `init` leaves the keyed state independent of the
  caller's bytes on return. In an asynchronous wrapper that posts a synchronous result, this
  applies when the bound call runs. A lazy operation still owns its secret until then.
- For browser AES-GCM, put the declaration alongside
  [`gcm_engine<backends::browser, KeySize>::start_import`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/backends/browser.hpp#L264-L295).
  [The bridge](https://github.com/webcpporg/crypto/blob/4ba903fb/src/browser/webcrypto.js#L422-L437)
  copies the raw bytes before that step returns. A JS copy can outlive the C++ buffer.
- [`async_engine<backends::browser>::from_key`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/backends/browser.hpp#L1619-L1644)
  adapts that operation. For the future owned path, move the secret into the `Start`
  callable held by [`async_settle`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/detail/browser/envelope.hpp#L348-L416).
  Create the view inside the callable, after moves. Take an independent local owner for
  the call and destroy it as soon as `start_import` returns. A borrowed reference through
  a public factory still follows that factory's documented lifetime.
- For an otherwise supported async import without the explicit guarantee, retain the
  input at a stable address until completion or safe abandonment. The handler's
  associated allocator is available at actual initiation. A backend that can continue
  reading that C++ buffer after cancellation must first take ownership or finish reading
  it before releasing it. A cancellation request alone proves neither condition.

Illustrative private declaration, with the enumerators scoped to the input of a single step.

```cpp
enum class key_input_lifetime {
    until_initiation_returns,
    until_completion
};

// Inside the browser GCM engine, beside start_import.
static constexpr auto start_import_key_lifetime =
    key_input_lifetime::until_initiation_returns;
```

Here **initiation** means the actual call to `start_import`. Returning an awaitable or
a deferred object can happen long before that call. Marking every operation of the browser
backend as an early consumer would lose this distinction. An alternative is to keep an
owned import entirely inside a private overload and let that overload determine the lifetime.
Compare the maintenance cost of both before adding customization points.

### Lookup and diagnostic order

1. Preserve the existing refusals for an unsupported algorithm, missing header or missing
   linked backend. A fallback for lifetime never grants a missing cryptographic capability.
2. For family engines, [`specialized_engine_v`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/detail/engines.hpp#L19-L44)
   can guard optional member lookup. A bare `requires` can instantiate a primary that
   deliberately fails a `static_assert`. The existing
   [`async_access`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/detail/async_access.hpp#L159-L204)
   is already a friend where private access is necessary.
3. For the asynchronous adapter, preserve
   [`backend::async_import_key`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/async.hpp#L683-L705).
   The browser GCM family engine has the specialization marker. The async adapter does
   not. Consult the selected operation only after its capability is known.
4. Use a compile-time check for an explicit, correctly typed constant. Keep the conservative
   path when no usable declaration exists. A third-party cipher may have no `backend_type`
   or private engine. Preserve the public `aead::cipher` concept. Support for an asynchronous
   factory still requires a compatible asynchronous operation.

## How to continue the review

Discuss one material choice at a time in Brazilian Portuguese. Write repository text in
English. Verify facts against pinned code and normative references, show small alternative
headers and identify tradeoffs. Preserve the decisions by meaning, since option letters
were reused in different discussions. A preference is still open to revision.

Keep the investigation separate from implementation. Wait for explicit owner approval of the
remaining architecture before producing an OpenSpec proposal or a final TDD plan. Follow
the separate [crypto](../../openspec/), [hash](../../../hash/openspec/) and
[secure](../../../secure/openspec/) roots where changes are actually necessary. Record
project acceptance only through the repository's normal review process.

## Source snapshots

The audit used these library checkouts. Recheck intervening changes when resuming.

| Repository | Reviewed revision | Revision in webcpp `7553b46` |
| --- | --- | --- |
| [webcpp](https://github.com/webcpporg/webcpp/tree/7553b4611f346f89b21aac408557b58171e77caa) | `7553b46` | superproject |
| [proposals](https://github.com/webcpporg/proposals/tree/1eae5bb5a8895d47b23b785764022909ea95c87b) | `1eae5bb` | research base |
| [crypto](https://github.com/webcpporg/crypto/tree/4ba903fbfdcd51090859796eb1b34aa46ea6d452) | `4ba903f` | `88f53b9` |
| [asio](https://github.com/webcpporg/asio/tree/30d35b801f7078e60ac2433bf62ecfd8c289e1a9) | `30d35b8` | `b15a5dd` |
| [secure](https://github.com/webcpporg/secure/tree/92de982fdf03f8f15f50ed753b07f0aee9392cc7) | `92de982` | `92de982` |
| [hash](https://github.com/webcpporg/hash/tree/eace61bdde1b12ae8105e0fda6a99ad863fc4645) | `eace61b` | `2663d29` |
| [codecs](https://github.com/webcpporg/codecs/tree/aad82e26fa5c10d78495794e2309390c5ebc0c4d) | `aad82e2` | `cf529a6` |
| [config](https://github.com/webcpporg/config/tree/9fb4210bdd9099d0f825732daf9b34afa9f5e6e8) | `9fb4210` | `9fb4210` |
