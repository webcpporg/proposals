# Native Bencode comparison against before

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | before | 0.061 | 0.058 | 0.066 | 0.067 |  |  |  | 1 | 144 |
| small | `view` | fix | 0.060 | 0.059 | 0.063 | 0.064 | 0.982 | 0.904..1.086 | noise | 1 | 144 |
| small | `view_fixed` | before | 0.055 | 0.054 | 0.062 | 0.062 |  |  |  | 0 | 0 |
| small | `view_fixed` | fix | 0.054 | 0.054 | 0.055 | 0.056 | 0.992 | 0.867..1.026 | noise | 0 | 0 |
| small | `find_view` | before | 0.034 | 0.033 | 0.039 | 0.039 |  |  |  | 0 | 0 |
| small | `find_view` | fix | 0.034 | 0.033 | 0.034 | 0.034 | 1.000 | 0.867..1.025 | noise | 0 | 0 |
| small | `view_and_find` | before | 0.071 | 0.066 | 0.081 | 0.081 |  |  |  | 1 | 144 |
| small | `view_and_find` | fix | 0.071 | 0.067 | 0.073 | 0.074 | 1.004 | 0.845..1.098 | noise | 1 | 144 |
| small | `events` | before | 0.098 | 0.094 | 0.108 | 0.110 |  |  |  | 1 | 48 |
| small | `events` | fix | 0.095 | 0.092 | 0.100 | 0.101 | 0.970 | 0.883..0.994 | noise | 1 | 48 |
| small | `events_64` | before | 0.097 | 0.094 | 0.109 | 0.109 |  |  |  | 1 | 48 |
| small | `events_64` | fix | 0.097 | 0.092 | 0.099 | 0.100 | 1.003 | 0.891..1.041 | noise | 1 | 48 |
| small | `cursor` | before | 0.108 | 0.103 | 0.122 | 0.123 |  |  |  | 0 | 0 |
| small | `cursor` | fix | 0.109 | 0.102 | 0.114 | 0.114 | 1.008 | 0.886..1.079 | noise | 0 | 0 |
| small | `parse_into` | before | 0.134 | 0.129 | 0.146 | 0.146 |  |  |  | 1 | 48 |
| small | `parse_into` | fix | 0.135 | 0.129 | 0.136 | 0.138 | 1.005 | 0.928..1.058 | noise | 1 | 48 |
| small | `cursor_typed` | before | 0.165 | 0.162 | 0.179 | 0.180 |  |  |  | 0 | 0 |
| small | `cursor_typed` | fix | 0.175 | 0.173 | 0.177 | 0.179 | 1.059 | 0.964..1.069 | noise | 0 | 0 |
| small | `parser_for_64` | before | 0.123 | 0.121 | 0.132 | 0.136 |  |  |  | 1 | 48 |
| small | `parser_for_64` | fix | 0.126 | 0.122 | 0.128 | 0.132 | 1.017 | 0.955..1.037 | noise | 1 | 48 |
| small | `project_only` | before | 0.018 | 0.018 | 0.019 | 0.020 |  |  |  | 0 | 0 |
| small | `project_only` | fix | 0.018 | 0.018 | 0.019 | 0.019 | 1.000 | 0.914..1.062 | noise | 0 | 0 |
| small | `view_and_project` | before | 0.076 | 0.075 | 0.090 | 0.090 |  |  |  | 1 | 144 |
| small | `view_and_project` | fix | 0.077 | 0.075 | 0.091 | 0.091 | 1.018 | 0.962..1.154 | noise | 1 | 144 |
| small | `serialize` | before | 0.187 | 0.180 | 0.206 | 0.219 |  |  |  | 4 | 57 |
| small | `serialize` | fix | 0.182 | 0.180 | 0.208 | 0.210 | 0.974 | 0.894..1.059 | noise | 4 | 57 |
| small | `serializer_64` | before | 0.164 | 0.154 | 0.180 | 0.181 |  |  |  | 3 | 57 |
| small | `serializer_64` | fix | 0.160 | 0.158 | 0.186 | 0.186 | 0.976 | 0.905..1.099 | noise | 3 | 57 |
| small | `codecs_decode` | before | 0.136 | 0.131 | 0.139 | 0.140 |  |  |  | 1 | 48 |
| small | `codecs_decode` | fix | 0.133 | 0.126 | 0.138 | 0.139 | 0.979 | 0.927..1.015 | noise | 1 | 48 |
| small | `codecs_encode` | before | 0.289 | 0.279 | 0.325 | 0.326 |  |  |  | 6 | 81 |
| small | `codecs_encode` | fix | 0.294 | 0.285 | 0.335 | 0.336 | 1.017 | 0.968..1.102 | noise | 6 | 81 |
| binary | `view` | before | 0.062 | 0.062 | 0.073 | 0.094 |  |  |  | 1 | 192 |
| binary | `view` | fix | 0.062 | 0.062 | 0.073 | 0.094 | 1.000 | 0.859..1.164 | noise | 1 | 192 |
| binary | `view_fixed` | before | 0.062 | 0.062 | 0.073 | 0.073 |  |  |  | 0 | 0 |
| binary | `view_fixed` | fix | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 0.859..1.000 | noise | 0 | 0 |
| binary | `find_view` | before | 0.042 | 0.042 | 0.042 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | fix | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 1.000..1.006 | noise | 0 | 0 |
| binary | `view_and_find` | before | 0.073 | 0.073 | 0.084 | 0.094 |  |  |  | 1 | 192 |
| binary | `view_and_find` | fix | 0.073 | 0.073 | 0.084 | 0.104 | 1.000 | 0.877..1.140 | noise | 1 | 192 |
| binary | `events` | before | 0.115 | 0.115 | 0.125 | 0.136 |  |  |  | 1 | 48 |
| binary | `events` | fix | 0.115 | 0.115 | 0.125 | 0.135 | 1.000 | 0.998..1.092 | noise | 1 | 48 |
| binary | `events_64` | before | 22.979 | 22.844 | 23.781 | 24.146 |  |  |  | 1 | 48 |
| binary | `events_64` | fix | 23.781 | 22.052 | 24.084 | 25.864 | 1.035 | 0.957..1.047 | noise | 1 | 48 |
| binary | `cursor` | before | 0.125 | 0.125 | 0.125 | 0.136 |  |  |  | 0 | 0 |
| binary | `cursor` | fix | 0.125 | 0.125 | 0.136 | 0.136 | 1.000 | 1.000..1.084 | noise | 0 | 0 |
| binary | `parse_into` | before | 3.260 | 3.177 | 3.458 | 3.458 |  |  |  | 2 | 262192 |
| binary | `parse_into` | fix | 3.240 | 3.208 | 3.292 | 3.354 | 0.994 | 0.937..1.036 | noise | 2 | 262192 |
| binary | `cursor_typed` | before | 3.240 | 3.208 | 3.427 | 3.479 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | fix | 3.250 | 3.240 | 3.271 | 3.323 | 1.003 | 0.948..1.020 | noise | 1 | 262144 |
| binary | `parser_for_64` | before | 43.510 | 42.750 | 45.948 | 46.156 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | fix | 43.511 | 43.177 | 46.219 | 46.635 | 1.000 | 0.996..1.030 | noise | 15 | 589872 |
| binary | `project_only` | before | 3.052 | 3.031 | 3.260 | 3.281 |  |  |  | 1 | 262144 |
| binary | `project_only` | fix | 3.062 | 3.021 | 3.250 | 3.292 | 1.003 | 0.983..1.027 | noise | 1 | 262144 |
| binary | `view_and_project` | before | 3.125 | 3.073 | 3.365 | 3.406 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | fix | 3.135 | 3.062 | 3.240 | 3.354 | 1.003 | 0.963..1.020 | noise | 2 | 262336 |
| binary | `serialize` | before | 11.511 | 11.479 | 12.302 | 12.417 |  |  |  | 10 | 394039 |
| binary | `serialize` | fix | 11.750 | 11.677 | 12.625 | 12.729 | 1.021 | 1.001..1.034 | noise | 10 | 394039 |
| binary | `serializer_64` | before | 19.239 | 17.459 | 21.261 | 21.990 |  |  |  | 3 | 57 |
| binary | `serializer_64` | fix | 17.833 | 17.469 | 18.469 | 19.208 | 0.927 | 0.869..1.001 | noise | 3 | 57 |
| binary | `codecs_decode` | before | 3.219 | 3.167 | 3.406 | 3.438 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | fix | 3.188 | 3.146 | 3.531 | 3.615 | 0.990 | 0.974..1.037 | noise | 2 | 262192 |
| binary | `codecs_encode` | before | 4.386 | 4.312 | 4.688 | 4.708 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | fix | 4.354 | 4.312 | 4.427 | 4.448 | 0.993 | 0.944..1.007 | noise | 6 | 262231 |
| records | `view` | before | 34.042 | 33.667 | 37.181 | 38.694 |  |  |  | 10 | 147456 |
| records | `view` | fix | 34.111 | 33.917 | 34.764 | 35.653 | 1.002 | 0.935..1.020 | noise | 10 | 147456 |
| records | `view_fixed` | before | 41.000 | 40.583 | 43.472 | 43.986 |  |  |  | 0 | 0 |
| records | `view_fixed` | fix | 41.083 | 40.250 | 41.445 | 42.986 | 1.002 | 0.926..1.017 | noise | 0 | 0 |
| records | `events` | before | 64.819 | 63.000 | 72.611 | 73.236 |  |  |  | 2 | 144 |
| records | `events` | fix | 65.028 | 63.708 | 66.875 | 67.764 | 1.003 | 0.896..1.038 | noise | 2 | 144 |
| records | `events_64` | before | 72.653 | 70.069 | 74.292 | 76.153 |  |  |  | 2 | 144 |
| records | `events_64` | fix | 70.667 | 67.722 | 72.153 | 73.958 | 0.973 | 0.915..1.024 | noise | 2 | 144 |
| records | `cursor` | before | 92.736 | 85.847 | 94.167 | 99.375 |  |  |  | 0 | 0 |
| records | `cursor` | fix | 92.917 | 88.055 | 95.681 | 96.861 | 1.002 | 0.950..1.115 | noise | 0 | 0 |
| records | `parse_into` | before | 113.153 | 110.722 | 116.597 | 118.875 |  |  |  | 19 | 77280 |
| records | `parse_into` | fix | 111.264 | 109.625 | 128.736 | 129.083 | 0.983 | 0.945..1.159 | noise | 19 | 77280 |
| records | `cursor_typed` | before | 154.986 | 149.222 | 159.278 | 163.319 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | fix | 160.375 | 153.153 | 166.653 | 168.305 | 1.035 | 0.966..1.079 | noise | 17 | 77184 |
| records | `parser_for_64` | before | 126.042 | 121.764 | 130.375 | 132.667 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | fix | 123.722 | 121.583 | 128.972 | 131.833 | 0.982 | 0.965..1.003 | noise | 19 | 77280 |
| records | `project_only` | before | 18.431 | 17.528 | 18.930 | 19.014 |  |  |  | 1 | 32768 |
| records | `project_only` | fix | 17.847 | 17.361 | 18.736 | 18.944 | 0.968 | 0.936..1.018 | noise | 1 | 32768 |
| records | `view_and_project` | before | 53.389 | 52.583 | 55.389 | 56.445 |  |  |  | 11 | 147456 |
| records | `view_and_project` | fix | 52.389 | 51.805 | 54.458 | 55.708 | 0.981 | 0.935..1.003 | noise | 11 | 147456 |
| records | `serialize` | before | 98.208 | 92.792 | 101.736 | 104.500 |  |  |  | 8 | 98567 |
| records | `serialize` | fix | 99.347 | 95.569 | 124.820 | 125.028 | 1.012 | 0.956..1.254 | noise | 8 | 98567 |
| records | `serializer_64` | before | 105.097 | 102.819 | 108.430 | 109.194 |  |  |  | 3 | 73 |
| records | `serializer_64` | fix | 103.056 | 101.389 | 105.361 | 108.861 | 0.981 | 0.962..1.012 | noise | 3 | 73 |
| records | `codecs_decode` | before | 111.583 | 107.236 | 113.611 | 116.889 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | fix | 110.542 | 106.736 | 116.042 | 117.000 | 0.991 | 0.957..1.031 | noise | 19 | 77280 |
| records | `codecs_encode` | before | 170.583 | 168.806 | 173.555 | 174.139 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | fix | 169.903 | 168.000 | 171.694 | 176.292 | 0.996 | 0.978..1.004 | noise | 6 | 41887 |
