# Native Bencode comparison against baseline

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | baseline | 0.060 | 0.059 | 0.063 | 0.068 |  |  |  | 1 | 144 |
| small | `view` | wire | 0.060 | 0.059 | 0.060 | 0.066 | 0.998 | 0.936..1.019 | noise | 1 | 144 |
| small | `view` | unit | 0.060 | 0.059 | 0.060 | 0.066 | 0.998 | 0.934..1.014 | noise | 1 | 144 |
| small | `view_fixed` | baseline | 0.055 | 0.053 | 0.056 | 0.059 |  |  |  | 0 | 0 |
| small | `view_fixed` | wire | 0.055 | 0.054 | 0.056 | 0.057 | 0.990 | 0.975..1.016 | noise | 0 | 0 |
| small | `view_fixed` | unit | 0.055 | 0.053 | 0.056 | 0.057 | 1.002 | 0.948..1.052 | noise | 0 | 0 |
| small | `find_view` | baseline | 0.034 | 0.033 | 0.035 | 0.036 |  |  |  | 0 | 0 |
| small | `find_view` | wire | 0.034 | 0.034 | 0.035 | 0.035 | 1.016 | 0.964..1.046 | noise | 0 | 0 |
| small | `find_view` | unit | 0.034 | 0.033 | 0.035 | 0.036 | 1.008 | 0.984..1.012 | noise | 0 | 0 |
| small | `view_and_find` | baseline | 0.069 | 0.067 | 0.074 | 0.074 |  |  |  | 1 | 144 |
| small | `view_and_find` | wire | 0.068 | 0.067 | 0.072 | 0.073 | 0.988 | 0.912..1.040 | noise | 1 | 144 |
| small | `view_and_find` | unit | 0.068 | 0.066 | 0.072 | 0.072 | 0.986 | 0.897..1.057 | noise | 1 | 144 |
| small | `events` | baseline | 0.098 | 0.095 | 0.104 | 0.107 |  |  |  | 1 | 48 |
| small | `events` | wire | 0.099 | 0.098 | 0.101 | 0.107 | 1.011 | 0.964..1.051 | noise | 1 | 48 |
| small | `events` | unit | 0.097 | 0.092 | 0.104 | 0.111 | 0.986 | 0.895..1.062 | noise | 1 | 48 |
| small | `events_64` | baseline | 0.098 | 0.095 | 0.100 | 0.103 |  |  |  | 1 | 48 |
| small | `events_64` | wire | 0.098 | 0.098 | 0.099 | 0.100 | 1.003 | 0.978..1.034 | noise | 1 | 48 |
| small | `events_64` | unit | 0.093 | 0.091 | 0.104 | 0.104 | 0.950 | 0.925..1.079 | noise | 1 | 48 |
| small | `parse_into` | baseline | 0.130 | 0.127 | 0.135 | 0.140 |  |  |  | 1 | 48 |
| small | `parse_into` | wire | 0.131 | 0.127 | 0.137 | 0.137 | 1.005 | 0.946..1.078 | noise | 1 | 48 |
| small | `parse_into` | unit | 0.135 | 0.133 | 0.137 | 0.142 | 1.038 | 1.015..1.076 | noise | 1 | 48 |
| small | `parser_for_64` | baseline | 0.127 | 0.124 | 0.128 | 0.133 |  |  |  | 1 | 48 |
| small | `parser_for_64` | wire | 0.126 | 0.120 | 0.131 | 0.133 | 0.996 | 0.947..1.056 | noise | 1 | 48 |
| small | `parser_for_64` | unit | 0.128 | 0.123 | 0.138 | 0.140 | 1.014 | 0.962..1.084 | noise | 1 | 48 |
| small | `project_only` | baseline | 0.015 | 0.015 | 0.015 | 0.018 |  |  |  | 0 | 0 |
| small | `project_only` | wire | 0.018 | 0.018 | 0.019 | 0.019 | 1.194 | 1.162..1.229 | slower | 0 | 0 |
| small | `project_only` | unit | 0.018 | 0.018 | 0.018 | 0.018 | 1.185 | 1.135..1.215 | slower | 0 | 0 |
| small | `view_and_project` | baseline | 0.072 | 0.069 | 0.076 | 0.077 |  |  |  | 1 | 144 |
| small | `view_and_project` | wire | 0.073 | 0.073 | 0.079 | 0.079 | 1.021 | 0.962..1.101 | noise | 1 | 144 |
| small | `view_and_project` | unit | 0.078 | 0.073 | 0.085 | 0.087 | 1.095 | 0.963..1.188 | noise | 1 | 144 |
| small | `serialize` | baseline | 0.179 | 0.174 | 0.186 | 0.191 |  |  |  | 4 | 55 |
| small | `serialize` | wire | 0.187 | 0.178 | 0.189 | 0.200 | 1.042 | 0.969..1.088 | noise heap | 4 | 57 |
| small | `serialize` | unit | 0.191 | 0.182 | 0.215 | 0.218 | 1.067 | 0.992..1.199 | noise heap | 4 | 57 |
| small | `serializer_64` | baseline | 0.161 | 0.157 | 0.169 | 0.170 |  |  |  | 3 | 41 |
| small | `serializer_64` | wire | 0.165 | 0.157 | 0.176 | 0.178 | 1.029 | 0.977..1.121 | noise heap | 3 | 57 |
| small | `serializer_64` | unit | 0.165 | 0.160 | 0.184 | 0.185 | 1.029 | 0.950..1.170 | noise heap | 3 | 57 |
| small | `codecs_decode` | baseline | 0.128 | 0.125 | 0.136 | 0.138 |  |  |  | 1 | 48 |
| small | `codecs_decode` | wire | 0.128 | 0.125 | 0.129 | 0.138 | 0.997 | 0.940..1.020 | noise | 1 | 48 |
| small | `codecs_decode` | unit | 0.129 | 0.127 | 0.138 | 0.144 | 1.009 | 0.942..1.051 | noise | 1 | 48 |
| small | `codecs_encode` | baseline | 0.279 | 0.270 | 0.290 | 0.292 |  |  |  | 6 | 65 |
| small | `codecs_encode` | wire | 0.290 | 0.287 | 0.292 | 0.302 | 1.039 | 0.996..1.081 | noise heap | 6 | 81 |
| small | `codecs_encode` | unit | 0.299 | 0.287 | 0.329 | 0.333 | 1.074 | 0.991..1.162 | noise heap | 6 | 81 |
| binary | `view` | baseline | 0.073 | 0.062 | 0.073 | 0.094 |  |  |  | 1 | 192 |
| binary | `view` | wire | 0.062 | 0.062 | 0.073 | 0.094 | 0.859 | 0.859..1.003 | noise | 1 | 192 |
| binary | `view` | unit | 0.062 | 0.062 | 0.073 | 0.084 | 0.859 | 0.859..1.003 | noise | 1 | 192 |
| binary | `view_fixed` | baseline | 0.062 | 0.062 | 0.062 | 0.073 |  |  |  | 0 | 0 |
| binary | `view_fixed` | wire | 0.062 | 0.062 | 0.062 | 0.083 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | unit | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `find_view` | baseline | 0.042 | 0.042 | 0.042 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | wire | 0.042 | 0.042 | 0.042 | 0.042 | 1.000 | 1.000..1.006 | noise | 0 | 0 |
| binary | `find_view` | unit | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 1.000..1.006 | noise | 0 | 0 |
| binary | `view_and_find` | baseline | 0.083 | 0.073 | 0.083 | 0.084 |  |  |  | 1 | 192 |
| binary | `view_and_find` | wire | 0.073 | 0.073 | 0.083 | 0.084 | 0.877 | 0.877..1.000 | noise | 1 | 192 |
| binary | `view_and_find` | unit | 0.083 | 0.083 | 0.094 | 0.104 | 1.000 | 1.000..1.284 | noise | 1 | 192 |
| binary | `events` | baseline | 0.115 | 0.115 | 0.125 | 0.125 |  |  |  | 1 | 48 |
| binary | `events` | wire | 0.115 | 0.115 | 0.136 | 0.146 | 1.002 | 0.916..1.183 | noise | 1 | 48 |
| binary | `events` | unit | 0.115 | 0.115 | 0.125 | 0.125 | 1.002 | 0.998..1.092 | noise | 1 | 48 |
| binary | `events_64` | baseline | 22.969 | 22.136 | 23.114 | 23.906 |  |  |  | 1 | 48 |
| binary | `events_64` | wire | 22.177 | 21.375 | 23.094 | 24.052 | 0.966 | 0.945..1.028 | noise | 1 | 48 |
| binary | `events_64` | unit | 23.094 | 22.969 | 27.073 | 32.521 | 1.005 | 0.997..1.179 | noise | 1 | 48 |
| binary | `parse_into` | baseline | 3.260 | 3.229 | 3.312 | 3.344 |  |  |  | 2 | 262192 |
| binary | `parse_into` | wire | 3.250 | 3.208 | 3.302 | 3.365 | 0.997 | 0.969..1.013 | noise | 2 | 262192 |
| binary | `parse_into` | unit | 3.260 | 3.188 | 3.583 | 3.625 | 1.000 | 0.978..1.096 | noise | 2 | 262192 |
| binary | `parser_for_64` | baseline | 43.792 | 42.938 | 44.427 | 45.344 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | wire | 44.594 | 43.333 | 45.573 | 46.240 | 1.018 | 0.990..1.060 | noise | 15 | 589872 |
| binary | `parser_for_64` | unit | 43.938 | 43.479 | 46.125 | 48.125 | 1.003 | 1.003..1.043 | noise | 15 | 589872 |
| binary | `project_only` | baseline | 3.062 | 3.031 | 3.073 | 3.104 |  |  |  | 1 | 262144 |
| binary | `project_only` | wire | 3.115 | 3.083 | 3.188 | 3.302 | 1.017 | 1.003..1.044 | noise | 1 | 262144 |
| binary | `project_only` | unit | 3.094 | 3.073 | 3.240 | 3.323 | 1.010 | 1.003..1.061 | noise | 1 | 262144 |
| binary | `view_and_project` | baseline | 3.167 | 3.125 | 3.229 | 3.271 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | wire | 3.177 | 3.125 | 3.385 | 3.438 | 1.003 | 0.968..1.083 | noise | 2 | 262336 |
| binary | `view_and_project` | unit | 3.146 | 3.094 | 3.292 | 3.500 | 0.993 | 0.958..1.053 | noise | 2 | 262336 |
| binary | `serialize` | baseline | 11.812 | 11.739 | 11.896 | 12.041 |  |  |  | 10 | 394023 |
| binary | `serialize` | wire | 11.969 | 11.739 | 13.062 | 13.281 | 1.013 | 0.994..1.113 | noise heap | 10 | 394039 |
| binary | `serialize` | unit | 11.844 | 11.396 | 13.708 | 13.812 | 1.003 | 0.958..1.168 | noise heap | 10 | 394039 |
| binary | `serializer_64` | baseline | 17.635 | 17.500 | 19.489 | 19.521 |  |  |  | 3 | 41 |
| binary | `serializer_64` | wire | 17.646 | 17.594 | 21.177 | 22.146 | 1.001 | 0.954..1.111 | noise heap | 3 | 57 |
| binary | `serializer_64` | unit | 18.354 | 17.614 | 19.271 | 19.333 | 1.041 | 0.942..1.093 | noise heap | 3 | 57 |
| binary | `codecs_decode` | baseline | 3.240 | 3.188 | 3.260 | 3.500 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | wire | 3.250 | 3.188 | 3.292 | 3.375 | 1.003 | 0.984..1.026 | noise | 2 | 262192 |
| binary | `codecs_decode` | unit | 3.208 | 3.167 | 3.365 | 6.302 | 0.990 | 0.977..1.042 | noise | 2 | 262192 |
| binary | `codecs_encode` | baseline | 4.375 | 4.344 | 4.500 | 4.562 |  |  |  | 6 | 262215 |
| binary | `codecs_encode` | wire | 4.427 | 4.354 | 4.583 | 4.698 | 1.012 | 0.977..1.031 | noise heap | 6 | 262231 |
| binary | `codecs_encode` | unit | 4.396 | 4.365 | 4.427 | 4.583 | 1.005 | 0.981..1.017 | noise heap | 6 | 262231 |
| records | `view` | baseline | 34.750 | 34.097 | 35.153 | 36.222 |  |  |  | 10 | 147456 |
| records | `view` | wire | 34.556 | 34.014 | 34.931 | 36.306 | 0.994 | 0.969..1.015 | noise | 10 | 147456 |
| records | `view` | unit | 34.583 | 34.069 | 35.819 | 40.194 | 0.995 | 0.969..1.051 | noise | 10 | 147456 |
| records | `view_fixed` | baseline | 41.208 | 40.194 | 41.708 | 42.347 |  |  |  | 0 | 0 |
| records | `view_fixed` | wire | 41.167 | 40.972 | 42.111 | 42.528 | 0.999 | 0.992..1.026 | noise | 0 | 0 |
| records | `view_fixed` | unit | 41.264 | 40.611 | 46.931 | 51.847 | 1.001 | 0.986..1.144 | noise | 0 | 0 |
| records | `events` | baseline | 66.445 | 64.097 | 68.917 | 71.361 |  |  |  | 2 | 144 |
| records | `events` | wire | 66.153 | 62.583 | 70.944 | 73.000 | 0.996 | 0.927..1.068 | noise | 2 | 144 |
| records | `events` | unit | 66.653 | 64.486 | 70.014 | 70.611 | 1.003 | 0.983..1.047 | noise | 2 | 144 |
| records | `events_64` | baseline | 71.917 | 69.278 | 73.361 | 77.083 |  |  |  | 2 | 144 |
| records | `events_64` | wire | 73.500 | 69.431 | 74.833 | 75.861 | 1.022 | 0.975..1.026 | noise | 2 | 144 |
| records | `events_64` | unit | 73.111 | 69.889 | 75.806 | 76.445 | 1.017 | 1.002..1.033 | noise | 2 | 144 |
| records | `parse_into` | baseline | 110.514 | 108.028 | 116.278 | 117.736 |  |  |  | 19 | 77280 |
| records | `parse_into` | wire | 115.292 | 111.222 | 117.722 | 123.430 | 1.043 | 0.992..1.078 | noise | 19 | 77280 |
| records | `parse_into` | unit | 109.778 | 108.347 | 119.278 | 119.556 | 0.993 | 0.944..1.079 | noise | 19 | 77280 |
| records | `parser_for_64` | baseline | 125.556 | 122.028 | 129.153 | 131.028 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | wire | 128.653 | 125.500 | 129.653 | 131.333 | 1.025 | 0.972..1.062 | noise | 19 | 77280 |
| records | `parser_for_64` | unit | 127.528 | 123.819 | 128.764 | 130.958 | 1.016 | 0.986..1.030 | noise | 19 | 77280 |
| records | `project_only` | baseline | 14.278 | 13.819 | 15.042 | 15.680 |  |  |  | 1 | 32768 |
| records | `project_only` | wire | 18.014 | 17.736 | 18.958 | 19.000 | 1.262 | 1.190..1.304 | slower | 1 | 32768 |
| records | `project_only` | unit | 17.931 | 17.639 | 18.194 | 18.958 | 1.256 | 1.197..1.317 | slower | 1 | 32768 |
| records | `view_and_project` | baseline | 49.639 | 48.056 | 51.583 | 55.236 |  |  |  | 11 | 147456 |
| records | `view_and_project` | wire | 54.903 | 52.653 | 56.889 | 58.361 | 1.106 | 1.064..1.152 | slower | 11 | 147456 |
| records | `view_and_project` | unit | 53.861 | 52.889 | 54.458 | 56.833 | 1.085 | 1.042..1.123 | slower | 11 | 147456 |
| records | `serialize` | baseline | 90.792 | 89.250 | 102.111 | 103.264 |  |  |  | 8 | 98551 |
| records | `serialize` | wire | 101.139 | 97.958 | 103.028 | 104.597 | 1.114 | 1.003..1.133 | noise heap | 8 | 98567 |
| records | `serialize` | unit | 101.486 | 98.694 | 106.403 | 106.917 | 1.118 | 1.005..1.176 | noise heap | 8 | 98567 |
| records | `serializer_64` | baseline | 96.972 | 93.417 | 103.611 | 104.194 |  |  |  | 3 | 57 |
| records | `serializer_64` | wire | 106.167 | 102.139 | 108.764 | 111.042 | 1.095 | 0.986..1.136 | noise heap | 3 | 73 |
| records | `serializer_64` | unit | 104.847 | 103.208 | 105.444 | 107.972 | 1.081 | 1.018..1.106 | noise heap | 3 | 73 |
| records | `codecs_decode` | baseline | 107.375 | 106.347 | 110.014 | 115.903 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | wire | 116.958 | 112.528 | 121.125 | 121.764 | 1.089 | 1.055..1.128 | slower | 19 | 77280 |
| records | `codecs_decode` | unit | 111.070 | 107.625 | 112.778 | 119.000 | 1.034 | 1.002..1.048 | noise | 19 | 77280 |
| records | `codecs_encode` | baseline | 150.556 | 148.833 | 152.528 | 154.319 |  |  |  | 6 | 41871 |
| records | `codecs_encode` | wire | 172.458 | 170.708 | 175.125 | 177.625 | 1.145 | 1.131..1.169 | slower heap | 6 | 41887 |
| records | `codecs_encode` | unit | 171.278 | 170.458 | 176.000 | 180.333 | 1.138 | 1.133..1.154 | slower heap | 6 | 41887 |
| small | `cursor` | unit | 0.109 | 0.102 | 0.113 | 0.114 |  |  | new | 0 | 0 |
| small | `cursor_typed` | unit | 0.168 | 0.164 | 0.172 | 0.174 |  |  | new | 0 | 0 |
| binary | `cursor` | unit | 0.125 | 0.125 | 0.250 | 0.260 |  |  | new | 0 | 0 |
| binary | `cursor_typed` | unit | 3.260 | 3.208 | 3.292 | 3.396 |  |  | new | 1 | 262144 |
| records | `cursor` | unit | 92.639 | 90.153 | 96.055 | 98.458 |  |  | new | 0 | 0 |
| records | `cursor_typed` | unit | 155.625 | 150.972 | 162.486 | 166.764 |  |  | new | 17 | 77184 |
