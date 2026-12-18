# Native Bencode measurements

Each row uses 155 batch averages. The p95 uses the nearest rank. MiB/s counts wire bytes, including borrowed payloads. The projection-only row starts with an existing index. Heap figures count requested bytes in a separate instrumented process. See the benchmark README for scope and limitations.

## Read the wire

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `view` | 24 | 0.118 | 0.202 | 193.9 | 1 | 144 |
| small | `lt_view` | 24 | 0.117 | 0.242 | 195.2 | 4 | 96 |
| small | `view_fixed` | 24 | 0.112 | 0.199 | 203.8 | 0 | 0 |
| small | `events` | 24 | 0.190 | 0.368 | 120.3 | 1 | 48 |
| small | `events_64` | 24 | 0.188 | 0.298 | 121.6 | 1 | 48 |
| binary | `view` | 262,174 | 0.143 | 0.205 | 1,742,359.7 | 1 | 192 |
| binary | `lt_view` | 262,174 | 0.136 | 0.147 | 1,845,229.6 | 4 | 96 |
| binary | `view_fixed` | 262,174 | 0.132 | 0.220 | 1,901,358.3 | 0 | 0 |
| binary | `events` | 262,174 | 0.242 | 0.287 | 1,034,244.5 | 1 | 48 |
| binary | `events_64` | 262,174 | 45.194 | 66.629 | 5,532.4 | 1 | 48 |
| records | `view` | 41,814 | 66.629 | 112.345 | 598.5 | 10 | 147,456 |
| records | `lt_view` | 41,814 | 54.218 | 113.615 | 735.5 | 14 | 98,304 |
| records | `view_fixed` | 41,814 | 79.202 | 117.914 | 503.5 | 0 | 0 |
| records | `events` | 41,814 | 160.496 | 217.453 | 248.5 | 2 | 144 |
| records | `events_64` | 41,814 | 177.448 | 220.859 | 224.7 | 2 | 144 |

## Borrow one encoded field

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `find_view` | 24 | 0.077 | 0.135 | 297.8 | 0 | 0 |
| small | `view_and_find` | 24 | 0.147 | 0.231 | 156.1 | 1 | 144 |
| binary | `find_view` | 262,174 | 0.093 | 0.148 | 2,674,102.8 | 0 | 0 |
| binary | `view_and_find` | 262,174 | 0.172 | 0.201 | 1,457,892.8 | 1 | 192 |

## Build typed records

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `parse_into` | 24 | 0.245 | 0.335 | 93.6 | 1 | 48 |
| small | `parser_for_64` | 24 | 0.237 | 0.441 | 96.4 | 1 | 48 |
| small | `codecs_decode` | 24 | 0.252 | 0.443 | 90.7 | 1 | 48 |
| small | `view_and_project` | 24 | 0.168 | 0.400 | 136.2 | 1 | 144 |
| binary | `parse_into` | 262,174 | 6.862 | 11.660 | 36,436.7 | 2 | 262,189 |
| binary | `parser_for_64` | 262,174 | 240.203 | 311.614 | 1,040.9 | 15 | 583,730 |
| binary | `codecs_decode` | 262,174 | 6.819 | 13.152 | 36,666.5 | 2 | 262,189 |
| binary | `view_and_project` | 262,174 | 6.748 | 7.727 | 37,049.5 | 2 | 262,333 |
| records | `parse_into` | 41,814 | 250.928 | 408.942 | 158.9 | 1,043 | 125,375 |
| records | `parser_for_64` | 41,814 | 278.686 | 456.307 | 143.1 | 1,043 | 125,375 |
| records | `codecs_decode` | 41,814 | 263.446 | 369.405 | 151.4 | 1,043 | 125,375 |
| records | `view_and_project` | 41,814 | 156.201 | 244.418 | 255.3 | 1,035 | 171,008 |

## Project an existing index

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `project_only` | 24 | 0.047 | 0.050 | 483.7 | 0 | 0 |
| binary | `project_only` | 262,174 | 6.583 | 11.204 | 37,979.5 | 1 | 262,141 |
| records | `project_only` | 41,814 | 75.496 | 153.586 | 528.2 | 1,025 | 72,704 |

## Write from typed records

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `serialize` | 24 | 0.288 | 0.495 | 79.4 | 4 | 41 |
| small | `codecs_encode` | 24 | 0.513 | 0.832 | 44.7 | 6 | 65 |
| small | `serializer_64` | 24 | 0.260 | 0.445 | 88.1 | 3 | 41 |
| binary | `serialize` | 262,174 | 232.218 | 319.772 | 1,076.7 | 11 | 786,441 |
| binary | `codecs_encode` | 262,174 | 12.581 | 21.494 | 19,873.5 | 6 | 262,215 |
| binary | `serializer_64` | 262,174 | 37.361 | 62.600 | 6,692.1 | 3 | 41 |
| records | `serialize` | 41,814 | 191.998 | 326.664 | 207.7 | 8 | 98,345 |
| records | `codecs_encode` | 41,814 | 313.538 | 473.659 | 127.2 | 6 | 41,855 |
| records | `serializer_64` | 41,814 | 202.272 | 332.891 | 197.1 | 3 | 41 |
