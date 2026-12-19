# Native Bencode comparison against base

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | base | 0.067 | 0.055 | 0.095 | 0.090 |  |  |  | 1 | 144 |
| small | `view` | final | 0.069 | 0.057 | 0.091 | 0.085 | 1.029 | 0.654..1.116 | noise | 1 | 144 |
| small | `view` | base2 | 0.070 | 0.054 | 0.099 | 0.097 | 1.039 | 0.818..1.797 | noise | 1 | 144 |
| small | `view_fixed` | base | 0.062 | 0.052 | 0.085 | 0.083 |  |  |  | 0 | 0 |
| small | `view_fixed` | final | 0.054 | 0.047 | 0.072 | 0.063 | 0.864 | 0.597..0.948 | faster | 0 | 0 |
| small | `view_fixed` | base2 | 0.064 | 0.053 | 0.092 | 0.091 | 1.022 | 0.800..1.782 | noise | 0 | 0 |
| small | `find_view` | base | 0.038 | 0.031 | 0.052 | 0.051 |  |  |  | 0 | 0 |
| small | `find_view` | final | 0.038 | 0.033 | 0.049 | 0.044 | 0.996 | 0.683..1.080 | noise | 0 | 0 |
| small | `find_view` | base2 | 0.039 | 0.033 | 0.057 | 0.055 | 1.025 | 0.803..1.823 | noise | 0 | 0 |
| small | `view_and_find` | base | 0.077 | 0.067 | 0.111 | 0.108 |  |  |  | 1 | 144 |
| small | `view_and_find` | final | 0.082 | 0.068 | 0.102 | 0.101 | 1.056 | 0.621..1.126 | noise | 1 | 144 |
| small | `view_and_find` | base2 | 0.081 | 0.067 | 0.112 | 0.112 | 1.045 | 0.789..1.669 | noise | 1 | 144 |
| small | `events` | base | 0.106 | 0.091 | 0.150 | 0.150 |  |  |  | 1 | 48 |
| small | `events` | final | 0.106 | 0.097 | 0.150 | 0.145 | 1.000 | 0.729..1.147 | noise | 1 | 48 |
| small | `events` | base2 | 0.107 | 0.097 | 0.161 | 0.158 | 1.005 | 0.732..1.763 | noise | 1 | 48 |
| small | `events_64` | base | 0.106 | 0.092 | 0.149 | 0.148 |  |  |  | 1 | 48 |
| small | `events_64` | final | 0.105 | 0.093 | 0.149 | 0.134 | 0.991 | 0.676..1.154 | noise | 1 | 48 |
| small | `events_64` | base2 | 0.106 | 0.097 | 0.161 | 0.153 | 1.000 | 0.759..1.755 | noise | 1 | 48 |
| small | `cursor` | base | 0.117 | 0.109 | 0.181 | 0.170 |  |  |  | 0 | 0 |
| small | `cursor` | final | 0.113 | 0.104 | 0.163 | 0.140 | 0.970 | 0.636..1.187 | noise | 0 | 0 |
| small | `cursor` | base2 | 0.117 | 0.110 | 0.174 | 0.172 | 1.000 | 0.649..1.551 | noise | 0 | 0 |
| small | `parse_into` | base | 0.146 | 0.125 | 0.224 | 0.197 |  |  |  | 1 | 48 |
| small | `parse_into` | final | 0.148 | 0.130 | 0.236 | 0.203 | 1.010 | 0.613..1.591 | noise | 1 | 48 |
| small | `parse_into` | base2 | 0.148 | 0.126 | 0.199 | 0.198 | 1.011 | 0.697..1.533 | noise | 1 | 48 |
| small | `cursor_typed` | base | 0.188 | 0.169 | 0.277 | 0.259 |  |  |  | 0 | 0 |
| small | `cursor_typed` | final | 0.188 | 0.164 | 0.289 | 0.262 | 1.000 | 0.696..1.452 | noise | 0 | 0 |
| small | `cursor_typed` | base2 | 0.189 | 0.168 | 0.261 | 0.258 | 1.009 | 0.733..1.549 | noise | 0 | 0 |
| small | `parser_for_64` | base | 0.145 | 0.128 | 0.201 | 0.197 |  |  |  | 1 | 48 |
| small | `parser_for_64` | final | 0.138 | 0.118 | 0.193 | 0.190 | 0.955 | 0.777..1.060 | noise | 1 | 48 |
| small | `parser_for_64` | base2 | 0.146 | 0.127 | 0.202 | 0.201 | 1.007 | 0.726..1.526 | noise | 1 | 48 |
| small | `project_only` | base | 0.021 | 0.017 | 0.027 | 0.027 |  |  |  | 0 | 0 |
| small | `project_only` | final | 0.020 | 0.018 | 0.034 | 0.029 | 0.967 | 0.852..1.647 | noise | 0 | 0 |
| small | `project_only` | base2 | 0.021 | 0.018 | 0.027 | 0.027 | 1.013 | 0.876..1.536 | noise | 0 | 0 |
| small | `view_and_project` | base | 0.087 | 0.076 | 0.115 | 0.109 |  |  |  | 1 | 144 |
| small | `view_and_project` | final | 0.088 | 0.075 | 0.167 | 0.119 | 1.014 | 0.820..1.987 | noise | 1 | 144 |
| small | `view_and_project` | base2 | 0.091 | 0.074 | 0.124 | 0.119 | 1.053 | 0.851..1.432 | noise | 1 | 144 |
| small | `serialize` | base | 0.210 | 0.180 | 0.277 | 0.271 |  |  |  | 4 | 57 |
| small | `serialize` | final | 0.210 | 0.181 | 0.290 | 0.287 | 0.998 | 0.865..1.343 | noise | 4 | 57 |
| small | `serialize` | base2 | 0.214 | 0.172 | 0.313 | 0.286 | 1.019 | 0.843..1.452 | noise | 4 | 57 |
| small | `serializer_64` | base | 0.186 | 0.160 | 0.244 | 0.240 |  |  |  | 3 | 57 |
| small | `serializer_64` | final | 0.186 | 0.165 | 0.254 | 0.250 | 1.000 | 0.861..1.315 | noise | 3 | 57 |
| small | `serializer_64` | base2 | 0.188 | 0.159 | 0.264 | 0.248 | 1.015 | 0.844..1.377 | noise | 3 | 57 |
| small | `codecs_decode` | base | 0.147 | 0.124 | 0.196 | 0.189 |  |  |  | 1 | 48 |
| small | `codecs_decode` | final | 0.147 | 0.129 | 0.206 | 0.194 | 0.998 | 0.853..1.384 | noise | 1 | 48 |
| small | `codecs_decode` | base2 | 0.152 | 0.129 | 0.226 | 0.203 | 1.033 | 0.819..1.466 | noise | 1 | 48 |
| small | `codecs_encode` | base | 0.333 | 0.290 | 0.492 | 0.439 |  |  |  | 6 | 81 |
| small | `codecs_encode` | final | 0.338 | 0.291 | 0.451 | 0.448 | 1.014 | 0.646..1.300 | noise | 6 | 81 |
| small | `codecs_encode` | base2 | 0.344 | 0.284 | 0.452 | 0.440 | 1.033 | 0.790..1.303 | noise | 6 | 81 |
| binary | `view` | base | 0.073 | 0.062 | 0.115 | 0.125 |  |  |  | 1 | 192 |
| binary | `view` | final | 0.073 | 0.062 | 0.104 | 0.115 | 1.000 | 0.638..1.252 | noise | 1 | 192 |
| binary | `view` | base2 | 0.073 | 0.062 | 0.104 | 0.104 | 1.000 | 0.727..1.500 | noise | 1 | 192 |
| binary | `view_fixed` | base | 0.073 | 0.062 | 0.104 | 0.104 |  |  |  | 0 | 0 |
| binary | `view_fixed` | final | 0.062 | 0.052 | 0.083 | 0.084 | 0.856 | 0.600..1.144 | noise | 0 | 0 |
| binary | `view_fixed` | base2 | 0.073 | 0.062 | 0.094 | 0.094 | 1.000 | 0.700..1.336 | noise | 0 | 0 |
| binary | `find_view` | base | 0.042 | 0.042 | 0.062 | 0.062 |  |  |  | 0 | 0 |
| binary | `find_view` | final | 0.042 | 0.042 | 0.062 | 0.062 | 1.000 | 0.668..1.246 | noise | 0 | 0 |
| binary | `find_view` | base2 | 0.042 | 0.042 | 0.062 | 0.062 | 1.000 | 0.803..1.246 | noise | 0 | 0 |
| binary | `view_and_find` | base | 0.084 | 0.073 | 0.135 | 0.125 |  |  |  | 1 | 192 |
| binary | `view_and_find` | final | 0.084 | 0.073 | 0.115 | 0.125 | 1.000 | 0.616..1.224 | noise | 1 | 192 |
| binary | `view_and_find` | base2 | 0.094 | 0.073 | 0.125 | 0.125 | 1.123 | 0.693..1.284 | noise | 1 | 192 |
| binary | `events` | base | 0.135 | 0.115 | 0.188 | 0.177 |  |  |  | 1 | 48 |
| binary | `events` | final | 0.135 | 0.115 | 0.177 | 0.177 | 1.000 | 0.667..1.308 | noise | 1 | 48 |
| binary | `events` | base2 | 0.136 | 0.115 | 0.177 | 0.167 | 1.002 | 0.723..1.250 | noise | 1 | 48 |
| binary | `events_64` | base | 26.948 | 22.323 | 39.011 | 37.261 |  |  |  | 1 | 48 |
| binary | `events_64` | final | 25.521 | 21.000 | 33.011 | 32.979 | 0.947 | 0.586..1.089 | noise | 1 | 48 |
| binary | `events_64` | base2 | 28.011 | 22.864 | 31.156 | 31.166 | 1.039 | 0.745..1.201 | noise | 1 | 48 |
| binary | `cursor` | base | 0.136 | 0.125 | 0.188 | 0.188 |  |  |  | 0 | 0 |
| binary | `cursor` | final | 0.136 | 0.115 | 0.188 | 0.177 | 1.000 | 0.723..1.153 | noise | 0 | 0 |
| binary | `cursor` | base2 | 0.136 | 0.115 | 0.167 | 0.167 | 1.000 | 0.723..1.231 | noise | 0 | 0 |
| binary | `parse_into` | base | 3.677 | 3.073 | 5.750 | 5.083 |  |  |  | 2 | 262192 |
| binary | `parse_into` | final | 3.729 | 3.062 | 5.427 | 5.052 | 1.014 | 0.618..1.241 | noise | 2 | 262192 |
| binary | `parse_into` | base2 | 3.823 | 3.031 | 4.427 | 4.406 | 1.040 | 0.712..1.310 | noise | 2 | 262192 |
| binary | `cursor_typed` | base | 3.604 | 3.052 | 5.542 | 4.906 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | final | 3.688 | 3.042 | 5.031 | 4.938 | 1.023 | 0.665..1.235 | noise | 1 | 262144 |
| binary | `cursor_typed` | base2 | 3.812 | 3.052 | 4.458 | 4.417 | 1.058 | 0.729..1.264 | noise | 1 | 262144 |
| binary | `parser_for_64` | base | 53.291 | 43.365 | 79.459 | 75.000 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | final | 59.739 | 47.375 | 79.302 | 75.594 | 1.121 | 0.692..1.398 | noise | 15 | 589872 |
| binary | `parser_for_64` | base2 | 54.312 | 43.094 | 72.875 | 72.458 | 1.019 | 0.698..1.279 | noise | 15 | 589872 |
| binary | `project_only` | base | 3.365 | 3.042 | 4.990 | 4.865 |  |  |  | 1 | 262144 |
| binary | `project_only` | final | 3.438 | 3.031 | 4.698 | 4.677 | 1.022 | 0.697..1.365 | noise | 1 | 262144 |
| binary | `project_only` | base2 | 3.469 | 3.021 | 5.864 | 4.708 | 1.031 | 0.758..1.371 | noise | 1 | 262144 |
| binary | `view_and_project` | base | 3.438 | 3.115 | 5.760 | 4.958 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | final | 3.448 | 3.104 | 4.823 | 4.812 | 1.003 | 0.611..1.361 | noise | 2 | 262336 |
| binary | `view_and_project` | base2 | 3.562 | 3.083 | 5.875 | 4.865 | 1.036 | 0.744..1.343 | noise | 2 | 262336 |
| binary | `serialize` | base | 13.688 | 10.833 | 22.552 | 20.511 |  |  |  | 10 | 394039 |
| binary | `serialize` | final | 13.396 | 11.156 | 20.906 | 20.761 | 0.979 | 0.591..1.492 | noise | 10 | 394039 |
| binary | `serialize` | base2 | 13.542 | 11.334 | 21.073 | 18.865 | 0.989 | 0.697..1.316 | noise | 10 | 394039 |
| binary | `serializer_64` | base | 19.854 | 17.458 | 29.364 | 28.823 |  |  |  | 3 | 57 |
| binary | `serializer_64` | final | 19.771 | 17.438 | 27.708 | 26.271 | 0.996 | 0.720..1.393 | noise | 3 | 57 |
| binary | `serializer_64` | base2 | 20.281 | 17.469 | 29.302 | 27.052 | 1.022 | 0.704..1.347 | noise | 3 | 57 |
| binary | `codecs_decode` | base | 3.583 | 3.177 | 6.240 | 5.021 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | final | 3.615 | 3.177 | 5.188 | 4.677 | 1.009 | 0.596..1.509 | noise | 2 | 262192 |
| binary | `codecs_decode` | base2 | 3.604 | 3.167 | 4.927 | 4.812 | 1.006 | 0.686..1.433 | noise | 2 | 262192 |
| binary | `codecs_encode` | base | 5.000 | 4.333 | 8.896 | 6.886 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | final | 4.969 | 4.333 | 6.885 | 6.614 | 0.994 | 0.587..1.377 | noise | 6 | 262231 |
| binary | `codecs_encode` | base2 | 4.948 | 4.323 | 7.021 | 6.479 | 0.990 | 0.674..1.404 | noise | 6 | 262231 |
| records | `view` | base | 38.875 | 33.389 | 51.195 | 51.486 |  |  |  | 10 | 147456 |
| records | `view` | final | 40.208 | 34.000 | 52.611 | 50.181 | 1.034 | 0.791..1.136 | noise | 10 | 147456 |
| records | `view` | base2 | 39.945 | 33.500 | 51.514 | 49.069 | 1.028 | 0.800..1.282 | noise | 10 | 147456 |
| records | `view_fixed` | base | 47.139 | 40.903 | 56.556 | 56.736 |  |  |  | 0 | 0 |
| records | `view_fixed` | final | 47.208 | 40.722 | 62.389 | 61.583 | 1.001 | 0.879..1.271 | noise | 0 | 0 |
| records | `view_fixed` | base2 | 47.097 | 41.014 | 62.083 | 61.667 | 0.999 | 0.801..1.265 | noise | 0 | 0 |
| records | `events` | base | 73.139 | 62.597 | 114.181 | 97.806 |  |  |  | 2 | 144 |
| records | `events` | final | 71.986 | 64.694 | 104.195 | 102.333 | 0.984 | 0.625..1.333 | noise | 2 | 144 |
| records | `events` | base2 | 72.972 | 64.486 | 109.694 | 105.625 | 0.998 | 0.810..1.344 | noise | 2 | 144 |
| records | `events_64` | base | 81.736 | 69.861 | 112.722 | 109.375 |  |  |  | 2 | 144 |
| records | `events_64` | final | 80.833 | 68.778 | 111.681 | 111.236 | 0.989 | 0.752..1.175 | noise | 2 | 144 |
| records | `events_64` | base2 | 80.319 | 69.333 | 106.167 | 107.681 | 0.983 | 0.733..1.183 | noise | 2 | 144 |
| records | `cursor` | base | 97.736 | 88.153 | 159.958 | 138.139 |  |  |  | 0 | 0 |
| records | `cursor` | final | 97.819 | 86.403 | 137.417 | 137.472 | 1.001 | 0.594..1.416 | noise | 0 | 0 |
| records | `cursor` | base2 | 98.625 | 88.264 | 135.167 | 132.319 | 1.009 | 0.641..1.356 | noise | 0 | 0 |
| records | `parse_into` | base | 125.486 | 108.708 | 151.833 | 155.944 |  |  |  | 19 | 77280 |
| records | `parse_into` | final | 126.403 | 108.139 | 167.070 | 166.903 | 1.007 | 0.884..1.257 | noise | 19 | 77280 |
| records | `parse_into` | base2 | 126.917 | 108.250 | 166.361 | 164.639 | 1.011 | 0.764..1.211 | noise | 19 | 77280 |
| records | `cursor_typed` | base | 182.000 | 155.708 | 273.528 | 245.639 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | final | 177.750 | 156.930 | 238.861 | 239.320 | 0.977 | 0.614..1.289 | noise | 17 | 77184 |
| records | `cursor_typed` | base2 | 178.458 | 151.805 | 214.236 | 230.625 | 0.981 | 0.672..1.175 | noise | 17 | 77184 |
| records | `parser_for_64` | base | 138.889 | 121.389 | 198.986 | 187.736 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | final | 145.056 | 120.806 | 190.014 | 183.611 | 1.044 | 0.677..1.124 | noise | 19 | 77280 |
| records | `parser_for_64` | base2 | 140.583 | 121.472 | 186.458 | 184.861 | 1.012 | 0.767..1.139 | noise | 19 | 77280 |
| records | `project_only` | base | 20.292 | 17.792 | 28.653 | 28.042 |  |  |  | 1 | 32768 |
| records | `project_only` | final | 22.986 | 18.139 | 27.930 | 28.208 | 1.133 | 0.718..1.437 | noise | 1 | 32768 |
| records | `project_only` | base2 | 20.458 | 17.583 | 29.472 | 28.278 | 1.008 | 0.708..1.413 | noise | 1 | 32768 |
| records | `view_and_project` | base | 64.195 | 50.750 | 81.778 | 82.597 |  |  |  | 11 | 147456 |
| records | `view_and_project` | final | 62.625 | 50.208 | 80.708 | 80.986 | 0.976 | 0.752..1.339 | noise | 11 | 147456 |
| records | `view_and_project` | base2 | 61.889 | 51.167 | 83.542 | 78.667 | 0.964 | 0.782..1.209 | noise | 11 | 147456 |
| records | `serialize` | base | 113.500 | 96.736 | 153.847 | 153.014 |  |  |  | 8 | 98567 |
| records | `serialize` | final | 113.875 | 97.944 | 153.597 | 151.792 | 1.003 | 0.792..1.338 | noise | 8 | 98567 |
| records | `serialize` | base2 | 115.833 | 93.333 | 164.361 | 150.542 | 1.021 | 0.733..1.174 | noise | 8 | 98567 |
| records | `serializer_64` | base | 120.792 | 101.181 | 155.292 | 157.222 |  |  |  | 3 | 73 |
| records | `serializer_64` | final | 121.250 | 98.847 | 157.333 | 157.333 | 1.004 | 0.718..1.281 | noise | 3 | 73 |
| records | `serializer_64` | base2 | 121.194 | 100.583 | 158.153 | 157.945 | 1.003 | 0.676..1.268 | noise | 3 | 73 |
| records | `codecs_decode` | base | 123.972 | 106.042 | 166.861 | 165.195 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | final | 130.542 | 106.014 | 163.069 | 163.528 | 1.053 | 0.710..1.272 | noise | 19 | 77280 |
| records | `codecs_decode` | base2 | 127.278 | 108.181 | 164.931 | 162.555 | 1.027 | 0.755..1.210 | noise | 19 | 77280 |
| records | `codecs_encode` | base | 198.667 | 166.528 | 302.958 | 265.611 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | final | 199.819 | 168.472 | 246.069 | 256.750 | 1.006 | 0.690..1.231 | noise | 6 | 41887 |
| records | `codecs_encode` | base2 | 195.875 | 168.028 | 257.153 | 258.125 | 0.986 | 0.684..1.266 | noise | 6 | 41887 |
