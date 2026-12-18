# Native Bencode measurements

Each row uses 155 batch averages. The p95 uses the nearest rank. MiB/s counts wire bytes, including borrowed payloads. The projection-only row starts with an existing index. Heap figures count requested bytes in a separate instrumented process. See the benchmark README for scope and limitations.

## Read the wire

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `view` | 24 | 0.137 | 0.241 | 166.8 | 1 | 144 |
| small | `lt_view` | 24 | 0.117 | 0.209 | 195.5 | 4 | 96 |
| small | `view_fixed` | 24 | 0.105 | 0.232 | 217.1 | 0 | 0 |
| small | `events` | 24 | 0.177 | 0.393 | 129.1 | 1 | 48 |
| small | `events_64` | 24 | 0.179 | 0.370 | 127.5 | 1 | 48 |
| binary | `view` | 262,174 | 0.174 | 0.192 | 1,434,884.4 | 1 | 192 |
| binary | `lt_view` | 262,174 | 0.132 | 0.144 | 1,890,575.5 | 4 | 96 |
| binary | `view_fixed` | 262,174 | 0.141 | 0.164 | 1,766,986.6 | 0 | 0 |
| binary | `events` | 262,174 | 0.225 | 0.245 | 1,110,004.9 | 1 | 48 |
| binary | `events_64` | 262,174 | 48.010 | 77.219 | 5,207.9 | 1 | 48 |
| records | `view` | 41,814 | 90.748 | 236.955 | 439.4 | 10 | 147,456 |
| records | `lt_view` | 41,814 | 55.449 | 118.877 | 719.2 | 14 | 98,304 |
| records | `view_fixed` | 41,814 | 87.547 | 139.661 | 455.5 | 0 | 0 |
| records | `events` | 41,814 | 152.506 | 298.943 | 261.5 | 2 | 144 |
| records | `events_64` | 41,814 | 170.661 | 582.457 | 233.7 | 2 | 144 |

## Borrow one encoded field

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `find_view` | 24 | 0.075 | 0.119 | 304.2 | 0 | 0 |
| small | `view_and_find` | 24 | 0.169 | 0.410 | 135.1 | 1 | 144 |
| binary | `find_view` | 262,174 | 0.110 | 0.123 | 2,283,366.3 | 0 | 0 |
| binary | `view_and_find` | 262,174 | 0.206 | 0.228 | 1,210,792.3 | 1 | 192 |

## Build typed records

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `parse_into` | 24 | 0.243 | 0.510 | 94.1 | 1 | 48 |
| small | `parser_for_64` | 24 | 0.248 | 0.628 | 92.3 | 1 | 48 |
| small | `codecs_decode` | 24 | 0.252 | 0.465 | 90.9 | 1 | 48 |
| small | `view_and_project` | 24 | 0.187 | 0.284 | 122.7 | 1 | 144 |
| binary | `parse_into` | 262,174 | 6.869 | 12.777 | 36,399.6 | 2 | 262,189 |
| binary | `parser_for_64` | 262,174 | 224.666 | 392.221 | 1,112.9 | 15 | 583,730 |
| binary | `codecs_decode` | 262,174 | 6.888 | 9.922 | 36,296.5 | 2 | 262,189 |
| binary | `view_and_project` | 262,174 | 6.808 | 10.799 | 36,728.4 | 2 | 262,333 |
| records | `parse_into` | 41,814 | 256.116 | 1003.262 | 155.7 | 1,043 | 125,375 |
| records | `parser_for_64` | 41,814 | 278.907 | 471.183 | 143.0 | 1,043 | 125,375 |
| records | `codecs_decode` | 41,814 | 248.040 | 357.729 | 160.8 | 1,043 | 125,375 |
| records | `view_and_project` | 41,814 | 173.533 | 242.415 | 229.8 | 1,035 | 171,008 |

## Project an existing index

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `project_only` | 24 | 0.046 | 0.051 | 499.4 | 0 | 0 |
| binary | `project_only` | 262,174 | 6.609 | 10.927 | 37,830.1 | 1 | 262,141 |
| records | `project_only` | 41,814 | 75.745 | 114.137 | 526.5 | 1,025 | 72,704 |

## Write from typed records

| Input | Operation | Bytes | Median µs | p95 µs | MiB/s | New calls | Peak B |
|---|---|---:|---:|---:|---:|---:|---:|
| small | `serialize` | 24 | 0.298 | 0.483 | 76.8 | 4 | 41 |
| small | `codecs_encode` | 24 | 0.522 | 0.779 | 43.9 | 6 | 65 |
| small | `serializer_64` | 24 | 0.268 | 0.365 | 85.4 | 3 | 41 |
| binary | `serialize` | 262,174 | 224.713 | 565.529 | 1,112.7 | 11 | 786,441 |
| binary | `codecs_encode` | 262,174 | 12.601 | 21.775 | 19,842.0 | 6 | 262,215 |
| binary | `serializer_64` | 262,174 | 38.684 | 61.220 | 6,463.3 | 3 | 41 |
| records | `serialize` | 41,814 | 178.528 | 218.714 | 223.4 | 8 | 98,345 |
| records | `codecs_encode` | 41,814 | 303.672 | 480.674 | 131.3 | 6 | 41,855 |
| records | `serializer_64` | 41,814 | 196.369 | 279.762 | 203.1 | 3 | 41 |
