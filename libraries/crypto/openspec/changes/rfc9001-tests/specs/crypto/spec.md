## ADDED Requirements

### Requirement: QUIC packet protection: RFC 9001 Appendix A's vectors
The library's tests SHALL reproduce RFC 9001 Appendix A.1 to A.4 byte for byte with the public API alone (`ciphers::gcm<aes128<B>>`, `ciphers::aes128<B>`, and webcpp::hash's `hkdf_extract` and `hkdf_expand` over pieces for HKDF-Expand-Label), on OpenSSL, on BearSSL with ctaes as the block cipher, and on the families' defaults, on every target where each pair builds, with exceptions on and off. The library MUST NOT gain a QUIC or TLS function for it.

#### Scenario: The Initial keys
- **WHEN** the test derives the initial secret from section 5.2's salt and the connection ID 0x8394c8f03e515708, then the client's and the server's secrets, keys, IVs and header protection keys with the "tls13 " labels
- **THEN** each equals A.1's value, and each encoded HkdfLabel equals A.1's label bytes

#### Scenario: The client's and the server's Initial packets
- **WHEN** the test protects A.2's and A.3's headers and payloads with the nonce `iv XOR packet number` and the header protection mask `AES-ECB(hp, sample)`
- **THEN** the packet equals the RFC's protected packet, and unprotecting the RFC's packet gives back its header and payload

#### Scenario: A tampered packet
- **WHEN** one bit of A.2's protected payload is flipped and the packet is unprotected
- **THEN** the open returns `authentication_failed` and the payload is zeroed

#### Scenario: The Retry integrity tag
- **WHEN** the test seals an empty plaintext under section 5.8's key and nonce with A.4's Retry pseudo-packet as associated data
- **THEN** the tag equals A.4's last 16 bytes, it opens, and with another original connection ID it does not

#### Scenario: A.5 waits for raw ChaCha20
- **WHEN** a reader looks for A.5 (ChaCha20-Poly1305 short header)
- **THEN** the design says it joins with the change `primitives`, whose `ciphers::chacha20` gives the header protection's keystream
