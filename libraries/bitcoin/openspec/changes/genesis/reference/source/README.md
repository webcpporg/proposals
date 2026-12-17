# webcpp::bitcoin

C++20 typed Bitcoin values and native validation over Bitcoin Core v32.1.
The convenience header exposes portable values. Include <webcpp/bitcoin/kernel.hpp>
and link libbitcoinkernel for the native features. Include test_clock.hpp separately in tests.

Use the adjacent reference/verify.sh for the isolated reference. After the parent
project registers the native dependency, run b2 libs/bitcoin/test libs/bitcoin/example
from the superproject root. Its existing Bitcoin pin cannot build this adapter.

Intended page: https://webcpp.org/libs/bitcoin/ after integration.
Distributed under the Boost Software License 1.0. The externally built Bitcoin
Core sources are distributed separately under their own license.
