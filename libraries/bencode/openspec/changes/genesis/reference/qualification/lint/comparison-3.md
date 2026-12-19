# Native Bencode comparison against base

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | base | 0.060 | 0.055 | 0.062 | 0.063 |  |  |  | 1 | 144 |
| small | `view` | final | 0.059 | 0.055 | 0.061 | 0.062 | 0.977 | 0.919..1.053 | noise | 1 | 144 |
| small | `view` | base2 | 0.060 | 0.055 | 0.072 | 0.070 | 1.005 | 0.908..1.220 | noise | 1 | 144 |
| small | `view_fixed` | base | 0.055 | 0.054 | 0.057 | 0.058 |  |  |  | 0 | 0 |
| small | `view_fixed` | final | 0.055 | 0.052 | 0.057 | 0.057 | 0.995 | 0.934..1.038 | noise | 0 | 0 |
| small | `view_fixed` | base2 | 0.056 | 0.053 | 0.057 | 0.057 | 1.010 | 0.967..1.047 | noise | 0 | 0 |
| small | `find_view` | base | 0.034 | 0.032 | 0.036 | 0.036 |  |  |  | 0 | 0 |
| small | `find_view` | final | 0.034 | 0.033 | 0.039 | 0.039 | 1.000 | 0.937..1.191 | noise | 0 | 0 |
| small | `find_view` | base2 | 0.035 | 0.033 | 0.036 | 0.036 | 1.016 | 0.972..1.096 | noise | 0 | 0 |
| small | `view_and_find` | base | 0.069 | 0.067 | 0.072 | 0.072 |  |  |  | 1 | 144 |
| small | `view_and_find` | final | 0.068 | 0.066 | 0.070 | 0.071 | 0.986 | 0.945..1.025 | noise | 1 | 144 |
| small | `view_and_find` | base2 | 0.069 | 0.066 | 0.078 | 0.078 | 1.002 | 0.941..1.165 | noise | 1 | 144 |
| small | `events` | base | 0.096 | 0.093 | 0.103 | 0.104 |  |  |  | 1 | 48 |
| small | `events` | final | 0.098 | 0.090 | 0.102 | 0.103 | 1.012 | 0.966..1.058 | noise | 1 | 48 |
| small | `events` | base2 | 0.097 | 0.090 | 0.106 | 0.107 | 1.007 | 0.880..1.135 | noise | 1 | 48 |
| small | `events_64` | base | 0.095 | 0.091 | 0.101 | 0.102 |  |  |  | 1 | 48 |
| small | `events_64` | final | 0.097 | 0.091 | 0.103 | 0.103 | 1.017 | 0.951..1.086 | noise | 1 | 48 |
| small | `events_64` | base2 | 0.095 | 0.089 | 0.104 | 0.102 | 0.994 | 0.910..1.101 | noise | 1 | 48 |
| small | `cursor` | base | 0.112 | 0.109 | 0.120 | 0.119 |  |  |  | 0 | 0 |
| small | `cursor` | final | 0.111 | 0.108 | 0.120 | 0.119 | 0.990 | 0.941..1.071 | noise | 0 | 0 |
| small | `cursor` | base2 | 0.112 | 0.108 | 0.117 | 0.117 | 0.993 | 0.926..1.071 | noise | 0 | 0 |
| small | `parse_into` | base | 0.132 | 0.129 | 0.136 | 0.136 |  |  |  | 1 | 48 |
| small | `parse_into` | final | 0.133 | 0.128 | 0.139 | 0.140 | 1.005 | 0.965..1.059 | noise | 1 | 48 |
| small | `parse_into` | base2 | 0.134 | 0.129 | 0.145 | 0.143 | 1.016 | 0.963..1.091 | noise | 1 | 48 |
| small | `cursor_typed` | base | 0.172 | 0.163 | 0.177 | 0.178 |  |  |  | 0 | 0 |
| small | `cursor_typed` | final | 0.172 | 0.166 | 0.180 | 0.181 | 1.005 | 0.969..1.100 | noise | 0 | 0 |
| small | `cursor_typed` | base2 | 0.170 | 0.166 | 0.181 | 0.181 | 0.993 | 0.951..1.052 | noise | 0 | 0 |
| small | `parser_for_64` | base | 0.132 | 0.130 | 0.135 | 0.137 |  |  |  | 1 | 48 |
| small | `parser_for_64` | final | 0.134 | 0.127 | 0.144 | 0.144 | 1.013 | 0.975..1.086 | noise | 1 | 48 |
| small | `parser_for_64` | base2 | 0.131 | 0.126 | 0.139 | 0.140 | 0.995 | 0.953..1.066 | noise | 1 | 48 |
| small | `project_only` | base | 0.018 | 0.018 | 0.019 | 0.020 |  |  |  | 0 | 0 |
| small | `project_only` | final | 0.018 | 0.018 | 0.019 | 0.019 | 0.993 | 0.928..1.079 | noise | 0 | 0 |
| small | `project_only` | base2 | 0.019 | 0.018 | 0.020 | 0.020 | 1.015 | 0.942..1.115 | noise | 0 | 0 |
| small | `view_and_project` | base | 0.077 | 0.075 | 0.091 | 0.091 |  |  |  | 1 | 144 |
| small | `view_and_project` | final | 0.077 | 0.074 | 0.098 | 0.097 | 1.000 | 0.889..1.283 | noise | 1 | 144 |
| small | `view_and_project` | base2 | 0.077 | 0.075 | 0.088 | 0.087 | 0.998 | 0.864..1.124 | noise | 1 | 144 |
| small | `serialize` | base | 0.185 | 0.173 | 0.207 | 0.206 |  |  |  | 4 | 57 |
| small | `serialize` | final | 0.184 | 0.176 | 0.227 | 0.226 | 0.995 | 0.894..1.271 | noise | 4 | 57 |
| small | `serialize` | base2 | 0.188 | 0.172 | 0.203 | 0.203 | 1.014 | 0.934..1.125 | noise | 4 | 57 |
| small | `serializer_64` | base | 0.162 | 0.154 | 0.179 | 0.179 |  |  |  | 3 | 57 |
| small | `serializer_64` | final | 0.163 | 0.156 | 0.197 | 0.192 | 1.004 | 0.894..1.250 | noise | 3 | 57 |
| small | `serializer_64` | base2 | 0.163 | 0.153 | 0.186 | 0.185 | 1.003 | 0.898..1.168 | noise | 3 | 57 |
| small | `codecs_decode` | base | 0.134 | 0.128 | 0.142 | 0.141 |  |  |  | 1 | 48 |
| small | `codecs_decode` | final | 0.131 | 0.126 | 0.146 | 0.145 | 0.978 | 0.929..1.120 | noise | 1 | 48 |
| small | `codecs_decode` | base2 | 0.133 | 0.128 | 0.142 | 0.140 | 0.991 | 0.915..1.090 | noise | 1 | 48 |
| small | `codecs_encode` | base | 0.289 | 0.278 | 0.326 | 0.323 |  |  |  | 6 | 81 |
| small | `codecs_encode` | final | 0.291 | 0.282 | 0.359 | 0.358 | 1.009 | 0.903..1.244 | noise | 6 | 81 |
| small | `codecs_encode` | base2 | 0.291 | 0.277 | 0.331 | 0.330 | 1.008 | 0.928..1.167 | noise | 6 | 81 |
| binary | `view` | base | 0.062 | 0.062 | 0.073 | 0.094 |  |  |  | 1 | 192 |
| binary | `view` | final | 0.062 | 0.062 | 0.073 | 0.084 | 1.000 | 0.856..1.168 | noise | 1 | 192 |
| binary | `view` | base2 | 0.062 | 0.062 | 0.073 | 0.084 | 1.000 | 0.856..1.168 | noise | 1 | 192 |
| binary | `view_fixed` | base | 0.062 | 0.062 | 0.073 | 0.073 |  |  |  | 0 | 0 |
| binary | `view_fixed` | final | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 0.859..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | base2 | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 0.859..1.000 | noise | 0 | 0 |
| binary | `find_view` | base | 0.042 | 0.042 | 0.042 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | final | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.994..1.006 | noise | 0 | 0 |
| binary | `find_view` | base2 | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.994..1.000 | noise | 0 | 0 |
| binary | `view_and_find` | base | 0.073 | 0.073 | 0.083 | 0.094 |  |  |  | 1 | 192 |
| binary | `view_and_find` | final | 0.073 | 0.073 | 0.083 | 0.094 | 1.000 | 0.877..1.140 | noise | 1 | 192 |
| binary | `view_and_find` | base2 | 0.073 | 0.073 | 0.094 | 0.094 | 1.000 | 0.877..1.284 | noise | 1 | 192 |
| binary | `events` | base | 0.115 | 0.115 | 0.125 | 0.125 |  |  |  | 1 | 48 |
| binary | `events` | final | 0.115 | 0.115 | 0.125 | 0.136 | 1.002 | 0.918..1.092 | noise | 1 | 48 |
| binary | `events` | base2 | 0.115 | 0.115 | 0.125 | 0.125 | 1.000 | 0.916..1.092 | noise | 1 | 48 |
| binary | `events_64` | base | 24.719 | 22.490 | 25.677 | 26.281 |  |  |  | 1 | 48 |
| binary | `events_64` | final | 24.323 | 22.906 | 25.823 | 26.136 | 0.984 | 0.923..1.141 | noise | 1 | 48 |
| binary | `events_64` | base2 | 24.709 | 22.989 | 26.208 | 26.312 | 1.000 | 0.923..1.142 | noise | 1 | 48 |
| binary | `cursor` | base | 0.125 | 0.115 | 0.136 | 0.136 |  |  |  | 0 | 0 |
| binary | `cursor` | final | 0.125 | 0.125 | 0.136 | 0.136 | 1.000 | 0.923..1.181 | noise | 0 | 0 |
| binary | `cursor` | base2 | 0.125 | 0.125 | 0.136 | 0.136 | 1.000 | 0.923..1.183 | noise | 0 | 0 |
| binary | `parse_into` | base | 3.281 | 3.010 | 3.438 | 3.438 |  |  |  | 2 | 262192 |
| binary | `parse_into` | final | 3.250 | 3.188 | 3.385 | 3.406 | 0.990 | 0.939..1.076 | noise | 2 | 262192 |
| binary | `parse_into` | base2 | 3.271 | 3.104 | 3.385 | 3.406 | 0.997 | 0.921..1.121 | noise | 2 | 262192 |
| binary | `cursor_typed` | base | 3.250 | 3.208 | 3.375 | 3.417 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | final | 3.250 | 3.208 | 3.354 | 3.406 | 1.000 | 0.957..1.035 | noise | 1 | 262144 |
| binary | `cursor_typed` | base2 | 3.240 | 3.177 | 3.344 | 3.375 | 0.997 | 0.941..1.042 | noise | 1 | 262144 |
| binary | `parser_for_64` | base | 44.271 | 43.146 | 49.042 | 48.906 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | final | 44.031 | 43.500 | 49.448 | 49.156 | 0.995 | 0.889..1.100 | noise | 15 | 589872 |
| binary | `parser_for_64` | base2 | 44.386 | 43.656 | 49.344 | 49.448 | 1.003 | 0.890..1.101 | noise | 15 | 589872 |
| binary | `project_only` | base | 3.104 | 3.010 | 3.354 | 3.240 |  |  |  | 1 | 262144 |
| binary | `project_only` | final | 3.062 | 3.010 | 3.156 | 3.156 | 0.987 | 0.916..1.027 | noise | 1 | 262144 |
| binary | `project_only` | base2 | 3.104 | 3.021 | 3.167 | 3.208 | 1.000 | 0.907..1.041 | noise | 1 | 262144 |
| binary | `view_and_project` | base | 3.156 | 3.115 | 3.292 | 3.312 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | final | 3.146 | 3.083 | 3.281 | 3.323 | 0.997 | 0.968..1.054 | noise | 2 | 262336 |
| binary | `view_and_project` | base2 | 3.167 | 3.094 | 3.250 | 3.271 | 1.003 | 0.952..1.040 | noise | 2 | 262336 |
| binary | `serialize` | base | 11.667 | 11.156 | 12.646 | 12.792 |  |  |  | 10 | 394039 |
| binary | `serialize` | final | 11.906 | 11.604 | 12.969 | 12.969 | 1.021 | 0.937..1.120 | noise | 10 | 394039 |
| binary | `serialize` | base2 | 11.844 | 11.479 | 14.219 | 14.239 | 1.015 | 0.915..1.231 | noise | 10 | 394039 |
| binary | `serializer_64` | base | 17.886 | 17.417 | 19.614 | 19.614 |  |  |  | 3 | 57 |
| binary | `serializer_64` | final | 17.979 | 17.521 | 24.167 | 24.135 | 1.005 | 0.893..1.355 | noise | 3 | 57 |
| binary | `serializer_64` | base2 | 18.271 | 17.469 | 22.459 | 22.459 | 1.022 | 0.908..1.192 | noise | 3 | 57 |
| binary | `codecs_decode` | base | 3.240 | 3.125 | 3.365 | 3.385 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | final | 3.229 | 3.135 | 4.031 | 4.021 | 0.997 | 0.941..1.240 | noise | 2 | 262192 |
| binary | `codecs_decode` | base2 | 3.240 | 3.156 | 3.333 | 3.365 | 1.000 | 0.947..1.042 | noise | 2 | 262192 |
| binary | `codecs_encode` | base | 4.417 | 4.281 | 4.500 | 4.521 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | final | 4.438 | 4.312 | 5.448 | 5.427 | 1.005 | 0.976..1.257 | noise | 6 | 262231 |
| binary | `codecs_encode` | base2 | 4.396 | 4.302 | 4.521 | 4.552 | 0.995 | 0.970..1.043 | noise | 6 | 262231 |
| records | `view` | base | 34.361 | 33.680 | 35.139 | 35.639 |  |  |  | 10 | 147456 |
| records | `view` | final | 33.736 | 33.250 | 42.486 | 41.986 | 0.982 | 0.963..1.257 | noise | 10 | 147456 |
| records | `view` | base2 | 34.306 | 33.847 | 35.069 | 35.694 | 0.998 | 0.965..1.032 | noise | 10 | 147456 |
| records | `view_fixed` | base | 42.083 | 40.528 | 42.958 | 43.514 |  |  |  | 0 | 0 |
| records | `view_fixed` | final | 41.833 | 40.375 | 48.750 | 47.917 | 0.994 | 0.956..1.192 | noise | 0 | 0 |
| records | `view_fixed` | base2 | 41.903 | 41.028 | 42.819 | 43.083 | 0.996 | 0.955..1.047 | noise | 0 | 0 |
| records | `events` | base | 66.042 | 61.486 | 70.708 | 71.042 |  |  |  | 2 | 144 |
| records | `events` | final | 65.972 | 63.583 | 75.514 | 74.500 | 0.999 | 0.918..1.203 | noise | 2 | 144 |
| records | `events` | base2 | 65.403 | 62.000 | 69.083 | 69.194 | 0.990 | 0.907..1.067 | noise | 2 | 144 |
| records | `events_64` | base | 72.222 | 69.181 | 76.514 | 76.514 |  |  |  | 2 | 144 |
| records | `events_64` | final | 73.375 | 71.236 | 81.111 | 80.361 | 1.016 | 0.935..1.172 | noise | 2 | 144 |
| records | `events_64` | base2 | 70.958 | 67.736 | 72.833 | 73.319 | 0.983 | 0.934..1.015 | noise | 2 | 144 |
| records | `cursor` | base | 92.528 | 88.653 | 95.986 | 99.486 |  |  |  | 0 | 0 |
| records | `cursor` | final | 93.583 | 88.806 | 100.250 | 100.111 | 1.011 | 0.930..1.094 | noise | 0 | 0 |
| records | `cursor` | base2 | 92.056 | 87.000 | 95.097 | 97.389 | 0.995 | 0.928..1.051 | noise | 0 | 0 |
| records | `parse_into` | base | 114.014 | 109.986 | 115.986 | 118.139 |  |  |  | 19 | 77280 |
| records | `parse_into` | final | 111.750 | 107.472 | 120.875 | 119.986 | 0.980 | 0.941..1.042 | noise | 19 | 77280 |
| records | `parse_into` | base2 | 112.042 | 109.611 | 114.806 | 118.778 | 0.983 | 0.953..1.028 | noise | 19 | 77280 |
| records | `cursor_typed` | base | 159.181 | 152.778 | 163.736 | 167.375 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | final | 161.722 | 154.681 | 168.931 | 170.695 | 1.016 | 0.972..1.088 | noise | 17 | 77184 |
| records | `cursor_typed` | base2 | 159.805 | 153.431 | 171.389 | 171.028 | 1.004 | 0.954..1.100 | noise | 17 | 77184 |
| records | `parser_for_64` | base | 126.222 | 123.445 | 128.153 | 130.917 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | final | 125.375 | 121.347 | 132.222 | 133.056 | 0.993 | 0.949..1.043 | noise | 19 | 77280 |
| records | `parser_for_64` | base2 | 124.458 | 120.500 | 126.194 | 129.542 | 0.986 | 0.968..1.019 | noise | 19 | 77280 |
| records | `project_only` | base | 18.014 | 17.111 | 18.681 | 18.694 |  |  |  | 1 | 32768 |
| records | `project_only` | final | 18.014 | 17.403 | 19.070 | 18.889 | 1.000 | 0.957..1.079 | noise | 1 | 32768 |
| records | `project_only` | base2 | 18.042 | 17.278 | 18.458 | 18.542 | 1.002 | 0.945..1.044 | noise | 1 | 32768 |
| records | `view_and_project` | base | 53.639 | 52.056 | 55.569 | 56.264 |  |  |  | 11 | 147456 |
| records | `view_and_project` | final | 53.931 | 51.639 | 55.486 | 56.236 | 1.005 | 0.951..1.059 | noise | 11 | 147456 |
| records | `view_and_project` | base2 | 53.000 | 52.264 | 54.875 | 56.153 | 0.988 | 0.944..1.054 | noise | 11 | 147456 |
| records | `serialize` | base | 99.986 | 95.431 | 102.375 | 103.889 |  |  |  | 8 | 98567 |
| records | `serialize` | final | 99.153 | 93.583 | 104.708 | 106.542 | 0.992 | 0.942..1.067 | noise | 8 | 98567 |
| records | `serialize` | base2 | 97.958 | 94.556 | 101.972 | 103.528 | 0.980 | 0.932..1.047 | noise | 8 | 98567 |
| records | `serializer_64` | base | 103.958 | 101.000 | 131.167 | 114.597 |  |  |  | 3 | 73 |
| records | `serializer_64` | final | 103.069 | 99.597 | 108.208 | 108.986 | 0.991 | 0.800..1.071 | noise | 3 | 73 |
| records | `serializer_64` | base2 | 102.597 | 98.597 | 106.653 | 108.639 | 0.987 | 0.796..1.034 | noise | 3 | 73 |
| records | `codecs_decode` | base | 111.917 | 106.736 | 115.320 | 116.430 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | final | 111.736 | 106.361 | 117.458 | 118.167 | 0.998 | 0.944..1.077 | noise | 19 | 77280 |
| records | `codecs_decode` | base2 | 110.361 | 108.264 | 115.042 | 115.917 | 0.986 | 0.961..1.067 | noise | 19 | 77280 |
| records | `codecs_encode` | base | 171.583 | 167.722 | 174.639 | 176.306 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | final | 170.556 | 168.514 | 178.195 | 178.458 | 0.994 | 0.972..1.039 | noise | 6 | 41887 |
| records | `codecs_encode` | base2 | 169.208 | 165.639 | 173.528 | 175.583 | 0.986 | 0.962..1.030 | noise | 6 | 41887 |
