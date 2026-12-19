# Native Bencode comparison against base

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | base | 0.059 | 0.055 | 0.061 | 0.063 |  |  |  | 1 | 144 |
| small | `view` | unit | 0.059 | 0.055 | 0.064 | 0.065 | 1.005 | 0.975..1.076 | noise | 1 | 144 |
| small | `view` | base2 | 0.059 | 0.055 | 0.062 | 0.062 | 1.012 | 0.941..1.099 | noise | 1 | 144 |
| small | `view_fixed` | base | 0.055 | 0.053 | 0.057 | 0.058 |  |  |  | 0 | 0 |
| small | `view_fixed` | unit | 0.056 | 0.054 | 0.057 | 0.057 | 1.008 | 0.966..1.060 | noise | 0 | 0 |
| small | `view_fixed` | base2 | 0.055 | 0.053 | 0.056 | 0.057 | 0.995 | 0.959..1.055 | noise | 0 | 0 |
| small | `find_view` | base | 0.034 | 0.032 | 0.035 | 0.036 |  |  |  | 0 | 0 |
| small | `find_view` | unit | 0.034 | 0.033 | 0.036 | 0.037 | 1.004 | 0.945..1.069 | noise | 0 | 0 |
| small | `find_view` | base2 | 0.034 | 0.033 | 0.035 | 0.035 | 0.992 | 0.957..1.047 | noise | 0 | 0 |
| small | `view_and_find` | base | 0.069 | 0.067 | 0.073 | 0.074 |  |  |  | 1 | 144 |
| small | `view_and_find` | unit | 0.070 | 0.067 | 0.075 | 0.076 | 1.008 | 0.927..1.031 | noise | 1 | 144 |
| small | `view_and_find` | base2 | 0.070 | 0.067 | 0.073 | 0.073 | 1.010 | 0.914..1.062 | noise | 1 | 144 |
| small | `events` | base | 0.099 | 0.090 | 0.104 | 0.106 |  |  |  | 1 | 48 |
| small | `events` | unit | 0.097 | 0.094 | 0.104 | 0.105 | 0.980 | 0.925..1.066 | noise | 1 | 48 |
| small | `events` | base2 | 0.097 | 0.092 | 0.102 | 0.103 | 0.982 | 0.952..1.039 | noise | 1 | 48 |
| small | `events_64` | base | 0.097 | 0.090 | 0.103 | 0.103 |  |  |  | 1 | 48 |
| small | `events_64` | unit | 0.097 | 0.092 | 0.103 | 0.104 | 1.001 | 0.941..1.086 | noise | 1 | 48 |
| small | `events_64` | base2 | 0.094 | 0.092 | 0.100 | 0.100 | 0.966 | 0.938..1.039 | noise | 1 | 48 |
| small | `cursor` | base | 0.109 | 0.106 | 0.116 | 0.117 |  |  |  | 0 | 0 |
| small | `cursor` | unit | 0.111 | 0.108 | 0.127 | 0.128 | 1.020 | 0.993..1.157 | noise | 0 | 0 |
| small | `cursor` | base2 | 0.112 | 0.110 | 0.115 | 0.116 | 1.027 | 0.962..1.054 | noise | 0 | 0 |
| small | `parse_into` | base | 0.133 | 0.128 | 0.141 | 0.141 |  |  |  | 1 | 48 |
| small | `parse_into` | unit | 0.133 | 0.127 | 0.140 | 0.140 | 0.997 | 0.900..1.048 | noise | 1 | 48 |
| small | `parse_into` | base2 | 0.135 | 0.127 | 0.139 | 0.139 | 1.015 | 0.948..1.066 | noise | 1 | 48 |
| small | `cursor_typed` | base | 0.173 | 0.166 | 0.179 | 0.182 |  |  |  | 0 | 0 |
| small | `cursor_typed` | unit | 0.171 | 0.169 | 0.188 | 0.188 | 0.987 | 0.967..1.052 | noise | 0 | 0 |
| small | `cursor_typed` | base2 | 0.171 | 0.164 | 0.175 | 0.176 | 0.988 | 0.947..1.049 | noise | 0 | 0 |
| small | `parser_for_64` | base | 0.134 | 0.128 | 0.140 | 0.142 |  |  |  | 1 | 48 |
| small | `parser_for_64` | unit | 0.133 | 0.127 | 0.144 | 0.145 | 0.988 | 0.963..1.035 | noise | 1 | 48 |
| small | `parser_for_64` | base2 | 0.131 | 0.129 | 0.141 | 0.141 | 0.974 | 0.922..1.031 | noise | 1 | 48 |
| small | `project_only` | base | 0.019 | 0.018 | 0.019 | 0.019 |  |  |  | 0 | 0 |
| small | `project_only` | unit | 0.019 | 0.017 | 0.019 | 0.019 | 0.993 | 0.919..1.023 | noise | 0 | 0 |
| small | `project_only` | base2 | 0.018 | 0.018 | 0.019 | 0.019 | 0.978 | 0.950..1.023 | noise | 0 | 0 |
| small | `view_and_project` | base | 0.078 | 0.073 | 0.094 | 0.095 |  |  |  | 1 | 144 |
| small | `view_and_project` | unit | 0.077 | 0.075 | 0.098 | 0.098 | 0.993 | 0.835..1.337 | noise | 1 | 144 |
| small | `view_and_project` | base2 | 0.077 | 0.075 | 0.091 | 0.091 | 0.996 | 0.818..1.234 | noise | 1 | 144 |
| small | `serialize` | base | 0.186 | 0.172 | 0.215 | 0.217 |  |  |  | 4 | 57 |
| small | `serialize` | unit | 0.184 | 0.178 | 0.231 | 0.233 | 0.990 | 0.914..1.295 | noise | 4 | 57 |
| small | `serialize` | base2 | 0.185 | 0.180 | 0.194 | 0.198 | 0.998 | 0.863..1.090 | noise | 4 | 57 |
| small | `serializer_64` | base | 0.164 | 0.153 | 0.195 | 0.195 |  |  |  | 3 | 57 |
| small | `serializer_64` | unit | 0.163 | 0.158 | 0.202 | 0.202 | 0.991 | 0.888..1.255 | noise | 3 | 57 |
| small | `serializer_64` | base2 | 0.164 | 0.160 | 0.181 | 0.182 | 1.001 | 0.819..1.117 | noise | 3 | 57 |
| small | `codecs_decode` | base | 0.132 | 0.127 | 0.146 | 0.146 |  |  |  | 1 | 48 |
| small | `codecs_decode` | unit | 0.133 | 0.128 | 0.141 | 0.141 | 1.005 | 0.913..1.095 | noise | 1 | 48 |
| small | `codecs_decode` | base2 | 0.133 | 0.123 | 0.138 | 0.138 | 1.006 | 0.908..1.068 | noise | 1 | 48 |
| small | `codecs_encode` | base | 0.292 | 0.281 | 0.352 | 0.352 |  |  |  | 6 | 81 |
| small | `codecs_encode` | unit | 0.294 | 0.283 | 0.378 | 0.378 | 1.005 | 0.903..1.335 | noise | 6 | 81 |
| small | `codecs_encode` | base2 | 0.287 | 0.282 | 0.332 | 0.333 | 0.981 | 0.803..1.173 | noise | 6 | 81 |
| binary | `view` | base | 0.062 | 0.062 | 0.073 | 0.084 |  |  |  | 1 | 192 |
| binary | `view` | unit | 0.062 | 0.062 | 0.083 | 0.094 | 1.000 | 0.856..1.332 | noise | 1 | 192 |
| binary | `view` | base2 | 0.062 | 0.062 | 0.073 | 0.094 | 1.000 | 0.856..1.168 | noise | 1 | 192 |
| binary | `view_fixed` | base | 0.062 | 0.062 | 0.062 | 0.073 |  |  |  | 0 | 0 |
| binary | `view_fixed` | unit | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | base2 | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `find_view` | base | 0.042 | 0.042 | 0.042 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | unit | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.994..1.006 | noise | 0 | 0 |
| binary | `find_view` | base2 | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 1.000..1.006 | noise | 0 | 0 |
| binary | `view_and_find` | base | 0.073 | 0.073 | 0.084 | 0.094 |  |  |  | 1 | 192 |
| binary | `view_and_find` | unit | 0.073 | 0.073 | 0.094 | 0.104 | 1.000 | 0.877..1.284 | noise | 1 | 192 |
| binary | `view_and_find` | base2 | 0.073 | 0.073 | 0.094 | 0.104 | 1.000 | 0.874..1.284 | noise | 1 | 192 |
| binary | `events` | base | 0.115 | 0.115 | 0.125 | 0.125 |  |  |  | 1 | 48 |
| binary | `events` | unit | 0.115 | 0.115 | 0.136 | 0.136 | 1.000 | 0.918..1.181 | noise | 1 | 48 |
| binary | `events` | base2 | 0.115 | 0.115 | 0.125 | 0.135 | 1.000 | 0.918..1.089 | noise | 1 | 48 |
| binary | `events_64` | base | 23.510 | 21.927 | 25.823 | 26.261 |  |  |  | 1 | 48 |
| binary | `events_64` | unit | 24.334 | 22.875 | 25.292 | 25.479 | 1.035 | 0.921..1.104 | noise | 1 | 48 |
| binary | `events_64` | base2 | 24.312 | 22.834 | 25.667 | 25.750 | 1.034 | 0.962..1.171 | noise | 1 | 48 |
| binary | `cursor` | base | 0.125 | 0.115 | 0.135 | 0.136 |  |  |  | 0 | 0 |
| binary | `cursor` | unit | 0.125 | 0.115 | 0.136 | 0.136 | 1.000 | 0.918..1.092 | noise | 0 | 0 |
| binary | `cursor` | base2 | 0.125 | 0.115 | 0.135 | 0.136 | 1.000 | 0.916..1.092 | noise | 0 | 0 |
| binary | `parse_into` | base | 3.240 | 3.052 | 3.354 | 3.375 |  |  |  | 2 | 262192 |
| binary | `parse_into` | unit | 3.260 | 3.167 | 3.365 | 3.385 | 1.006 | 0.947..1.068 | noise | 2 | 262192 |
| binary | `parse_into` | base2 | 3.260 | 3.198 | 3.354 | 3.365 | 1.006 | 0.953..1.077 | noise | 2 | 262192 |
| binary | `cursor_typed` | base | 3.219 | 3.031 | 3.396 | 3.406 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | unit | 3.240 | 3.146 | 3.312 | 3.344 | 1.007 | 0.962..1.048 | noise | 1 | 262144 |
| binary | `cursor_typed` | base2 | 3.229 | 3.052 | 3.333 | 3.344 | 1.003 | 0.927..1.096 | noise | 1 | 262144 |
| binary | `parser_for_64` | base | 43.916 | 43.094 | 45.729 | 46.979 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | unit | 43.677 | 42.844 | 50.584 | 50.688 | 0.995 | 0.937..1.174 | noise | 15 | 589872 |
| binary | `parser_for_64` | base2 | 43.812 | 43.531 | 50.740 | 50.854 | 0.998 | 0.970..1.157 | noise | 15 | 589872 |
| binary | `project_only` | base | 3.083 | 3.031 | 3.188 | 3.208 |  |  |  | 1 | 262144 |
| binary | `project_only` | unit | 3.042 | 3.000 | 3.156 | 3.156 | 0.987 | 0.954..1.021 | noise | 1 | 262144 |
| binary | `project_only` | base2 | 3.062 | 3.010 | 3.104 | 3.115 | 0.993 | 0.964..1.010 | noise | 1 | 262144 |
| binary | `view_and_project` | base | 3.135 | 3.062 | 3.250 | 3.510 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | unit | 3.135 | 3.104 | 3.229 | 3.354 | 1.000 | 0.958..1.054 | noise | 2 | 262336 |
| binary | `view_and_project` | base2 | 3.135 | 3.094 | 3.250 | 3.260 | 1.000 | 0.958..1.061 | noise | 2 | 262336 |
| binary | `serialize` | base | 11.489 | 10.864 | 14.552 | 14.604 |  |  |  | 10 | 394039 |
| binary | `serialize` | unit | 11.531 | 11.334 | 13.719 | 13.750 | 1.004 | 0.870..1.194 | noise | 10 | 394039 |
| binary | `serialize` | base2 | 11.469 | 11.385 | 12.792 | 12.844 | 0.998 | 0.797..1.113 | noise | 10 | 394039 |
| binary | `serializer_64` | base | 17.833 | 17.417 | 19.156 | 19.167 |  |  |  | 3 | 57 |
| binary | `serializer_64` | unit | 18.062 | 17.417 | 20.562 | 20.562 | 1.013 | 0.938..1.122 | noise | 3 | 57 |
| binary | `serializer_64` | base2 | 17.531 | 17.406 | 18.271 | 19.188 | 0.983 | 0.930..1.026 | noise | 3 | 57 |
| binary | `codecs_decode` | base | 3.208 | 3.146 | 3.375 | 3.438 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | unit | 3.208 | 3.125 | 3.271 | 3.365 | 1.000 | 0.969..1.016 | noise | 2 | 262192 |
| binary | `codecs_decode` | base2 | 3.198 | 3.156 | 3.292 | 3.292 | 0.997 | 0.951..1.026 | noise | 2 | 262192 |
| binary | `codecs_encode` | base | 4.385 | 4.312 | 4.521 | 4.542 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | unit | 4.344 | 4.302 | 4.500 | 4.511 | 0.991 | 0.954..1.041 | noise | 6 | 262231 |
| binary | `codecs_encode` | base2 | 4.364 | 4.302 | 4.500 | 4.511 | 0.995 | 0.965..1.041 | noise | 6 | 262231 |
| records | `view` | base | 33.958 | 33.639 | 35.486 | 35.736 |  |  |  | 10 | 147456 |
| records | `view` | unit | 33.917 | 33.292 | 35.125 | 35.750 | 0.999 | 0.976..1.026 | noise | 10 | 147456 |
| records | `view` | base2 | 33.945 | 33.695 | 34.556 | 35.722 | 1.000 | 0.953..1.009 | noise | 10 | 147456 |
| records | `view_fixed` | base | 41.778 | 40.375 | 42.458 | 43.333 |  |  |  | 0 | 0 |
| records | `view_fixed` | unit | 41.778 | 40.820 | 41.972 | 42.694 | 1.000 | 0.984..1.030 | noise | 0 | 0 |
| records | `view_fixed` | base2 | 41.653 | 40.889 | 42.236 | 42.542 | 0.997 | 0.979..1.041 | noise | 0 | 0 |
| records | `events` | base | 64.125 | 62.764 | 67.694 | 68.292 |  |  |  | 2 | 144 |
| records | `events` | unit | 68.528 | 63.167 | 70.695 | 70.903 | 1.069 | 0.957..1.092 | noise | 2 | 144 |
| records | `events` | base2 | 65.569 | 64.347 | 68.222 | 68.542 | 1.023 | 0.969..1.074 | noise | 2 | 144 |
| records | `events_64` | base | 71.653 | 68.375 | 72.444 | 73.778 |  |  |  | 2 | 144 |
| records | `events_64` | unit | 72.347 | 68.944 | 76.028 | 76.931 | 1.010 | 0.962..1.074 | noise | 2 | 144 |
| records | `events_64` | base2 | 71.722 | 68.444 | 74.375 | 74.944 | 1.001 | 0.955..1.056 | noise | 2 | 144 |
| records | `cursor` | base | 92.472 | 87.792 | 97.847 | 99.639 |  |  |  | 0 | 0 |
| records | `cursor` | unit | 90.708 | 87.153 | 96.667 | 98.681 | 0.981 | 0.927..1.062 | noise | 0 | 0 |
| records | `cursor` | base2 | 92.069 | 88.486 | 96.583 | 98.583 | 0.996 | 0.938..1.100 | noise | 0 | 0 |
| records | `parse_into` | base | 113.125 | 108.056 | 124.375 | 124.708 |  |  |  | 19 | 77280 |
| records | `parse_into` | unit | 108.930 | 107.514 | 115.583 | 116.583 | 0.963 | 0.929..1.009 | noise | 19 | 77280 |
| records | `parse_into` | base2 | 111.681 | 109.903 | 114.945 | 117.930 | 0.987 | 0.912..1.064 | noise | 19 | 77280 |
| records | `cursor_typed` | base | 156.930 | 153.597 | 167.278 | 169.000 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | unit | 159.972 | 154.903 | 166.181 | 167.778 | 1.019 | 0.978..1.074 | noise | 17 | 77184 |
| records | `cursor_typed` | base2 | 157.694 | 153.403 | 162.528 | 167.458 | 1.005 | 0.948..1.044 | noise | 17 | 77184 |
| records | `parser_for_64` | base | 126.556 | 123.000 | 131.708 | 133.111 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | unit | 124.917 | 121.014 | 127.944 | 130.708 | 0.987 | 0.949..1.013 | noise | 19 | 77280 |
| records | `parser_for_64` | base2 | 124.055 | 121.986 | 128.431 | 130.028 | 0.980 | 0.927..1.026 | noise | 19 | 77280 |
| records | `project_only` | base | 18.056 | 17.583 | 18.833 | 19.153 |  |  |  | 1 | 32768 |
| records | `project_only` | unit | 18.097 | 17.736 | 18.764 | 18.819 | 1.002 | 0.964..1.048 | noise | 1 | 32768 |
| records | `project_only` | base2 | 18.028 | 17.597 | 18.264 | 18.528 | 0.998 | 0.934..1.025 | noise | 1 | 32768 |
| records | `view_and_project` | base | 52.861 | 51.625 | 56.083 | 56.986 |  |  |  | 11 | 147456 |
| records | `view_and_project` | unit | 53.306 | 51.805 | 54.472 | 56.014 | 1.008 | 0.947..1.048 | noise | 11 | 147456 |
| records | `view_and_project` | base2 | 54.070 | 51.889 | 54.917 | 55.792 | 1.023 | 0.968..1.044 | noise | 11 | 147456 |
| records | `serialize` | base | 99.000 | 92.945 | 102.583 | 102.833 |  |  |  | 8 | 98567 |
| records | `serialize` | unit | 98.347 | 96.597 | 101.083 | 104.167 | 0.993 | 0.959..1.062 | noise | 8 | 98567 |
| records | `serialize` | base2 | 94.986 | 94.097 | 99.264 | 102.431 | 0.959 | 0.917..1.036 | noise | 8 | 98567 |
| records | `serializer_64` | base | 103.000 | 101.056 | 106.264 | 108.056 |  |  |  | 3 | 73 |
| records | `serializer_64` | unit | 102.167 | 99.333 | 104.264 | 106.125 | 0.992 | 0.945..0.999 | noise | 3 | 73 |
| records | `serializer_64` | base2 | 102.611 | 97.097 | 105.125 | 105.333 | 0.996 | 0.934..1.023 | noise | 3 | 73 |
| records | `codecs_decode` | base | 112.125 | 109.375 | 121.250 | 121.431 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | unit | 108.292 | 107.111 | 111.444 | 115.250 | 0.966 | 0.914..0.994 | noise | 19 | 77280 |
| records | `codecs_decode` | base2 | 112.764 | 108.583 | 118.236 | 118.347 | 1.006 | 0.896..1.069 | noise | 19 | 77280 |
| records | `codecs_encode` | base | 170.695 | 166.917 | 174.333 | 179.097 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | unit | 171.819 | 167.264 | 175.056 | 176.236 | 1.007 | 0.980..1.022 | noise | 6 | 41887 |
| records | `codecs_encode` | base2 | 170.292 | 168.375 | 175.250 | 176.139 | 0.998 | 0.973..1.033 | noise | 6 | 41887 |
