# Native Bencode comparison against base

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | base | 0.060 | 0.057 | 0.062 | 0.063 |  |  |  | 1 | 144 |
| small | `view` | unit | 0.059 | 0.057 | 0.062 | 0.062 | 0.988 | 0.947..1.056 | noise | 1 | 144 |
| small | `view` | base2 | 0.059 | 0.058 | 0.064 | 0.066 | 0.993 | 0.938..1.072 | noise | 1 | 144 |
| small | `view_fixed` | base | 0.056 | 0.054 | 0.058 | 0.058 |  |  |  | 0 | 0 |
| small | `view_fixed` | unit | 0.055 | 0.054 | 0.057 | 0.057 | 0.988 | 0.948..1.046 | noise | 0 | 0 |
| small | `view_fixed` | base2 | 0.055 | 0.054 | 0.058 | 0.058 | 0.990 | 0.952..1.041 | noise | 0 | 0 |
| small | `find_view` | base | 0.034 | 0.033 | 0.042 | 0.041 |  |  |  | 0 | 0 |
| small | `find_view` | unit | 0.034 | 0.033 | 0.035 | 0.035 | 0.980 | 0.825..1.021 | noise | 0 | 0 |
| small | `find_view` | base2 | 0.035 | 0.033 | 0.036 | 0.036 | 1.008 | 0.821..1.067 | noise | 0 | 0 |
| small | `view_and_find` | base | 0.068 | 0.066 | 0.072 | 0.072 |  |  |  | 1 | 144 |
| small | `view_and_find` | unit | 0.068 | 0.066 | 0.071 | 0.071 | 1.000 | 0.942..1.050 | noise | 1 | 144 |
| small | `view_and_find` | base2 | 0.068 | 0.067 | 0.072 | 0.072 | 1.010 | 0.944..1.055 | noise | 1 | 144 |
| small | `events` | base | 0.097 | 0.092 | 0.104 | 0.104 |  |  |  | 1 | 48 |
| small | `events` | unit | 0.097 | 0.092 | 0.100 | 0.102 | 1.003 | 0.935..1.046 | noise | 1 | 48 |
| small | `events` | base2 | 0.096 | 0.091 | 0.099 | 0.104 | 0.993 | 0.937..1.066 | noise | 1 | 48 |
| small | `events_64` | base | 0.096 | 0.091 | 0.101 | 0.101 |  |  |  | 1 | 48 |
| small | `events_64` | unit | 0.095 | 0.090 | 0.100 | 0.100 | 0.989 | 0.946..1.088 | noise | 1 | 48 |
| small | `events_64` | base2 | 0.095 | 0.092 | 0.099 | 0.099 | 0.986 | 0.933..1.055 | noise | 1 | 48 |
| small | `cursor` | base | 0.113 | 0.110 | 0.117 | 0.118 |  |  |  | 0 | 0 |
| small | `cursor` | unit | 0.113 | 0.109 | 0.118 | 0.117 | 1.006 | 0.927..1.052 | noise | 0 | 0 |
| small | `cursor` | base2 | 0.112 | 0.109 | 0.116 | 0.116 | 0.996 | 0.956..1.044 | noise | 0 | 0 |
| small | `parse_into` | base | 0.133 | 0.130 | 0.142 | 0.142 |  |  |  | 1 | 48 |
| small | `parse_into` | unit | 0.132 | 0.128 | 0.138 | 0.138 | 0.986 | 0.925..1.041 | noise | 1 | 48 |
| small | `parse_into` | base2 | 0.134 | 0.127 | 0.151 | 0.149 | 1.003 | 0.922..1.114 | noise | 1 | 48 |
| small | `cursor_typed` | base | 0.171 | 0.166 | 0.179 | 0.179 |  |  |  | 0 | 0 |
| small | `cursor_typed` | unit | 0.170 | 0.166 | 0.177 | 0.177 | 0.996 | 0.941..1.065 | noise | 0 | 0 |
| small | `cursor_typed` | base2 | 0.173 | 0.166 | 0.186 | 0.184 | 1.009 | 0.955..1.121 | noise | 0 | 0 |
| small | `parser_for_64` | base | 0.134 | 0.129 | 0.138 | 0.139 |  |  |  | 1 | 48 |
| small | `parser_for_64` | unit | 0.130 | 0.126 | 0.137 | 0.140 | 0.973 | 0.921..1.044 | noise | 1 | 48 |
| small | `parser_for_64` | base2 | 0.134 | 0.127 | 0.137 | 0.139 | 1.001 | 0.929..1.043 | noise | 1 | 48 |
| small | `project_only` | base | 0.018 | 0.018 | 0.021 | 0.021 |  |  |  | 0 | 0 |
| small | `project_only` | unit | 0.018 | 0.018 | 0.019 | 0.019 | 0.992 | 0.846..1.079 | noise | 0 | 0 |
| small | `project_only` | base2 | 0.018 | 0.018 | 0.019 | 0.019 | 0.985 | 0.873..1.024 | noise | 0 | 0 |
| small | `view_and_project` | base | 0.076 | 0.074 | 0.078 | 0.078 |  |  |  | 1 | 144 |
| small | `view_and_project` | unit | 0.076 | 0.073 | 0.083 | 0.082 | 1.009 | 0.969..1.090 | noise | 1 | 144 |
| small | `view_and_project` | base2 | 0.075 | 0.074 | 0.079 | 0.079 | 0.989 | 0.950..1.050 | noise | 1 | 144 |
| small | `serialize` | base | 0.180 | 0.177 | 0.190 | 0.192 |  |  |  | 4 | 57 |
| small | `serialize` | unit | 0.182 | 0.175 | 0.189 | 0.196 | 1.009 | 0.938..1.064 | noise | 4 | 57 |
| small | `serialize` | base2 | 0.184 | 0.175 | 0.192 | 0.193 | 1.023 | 0.945..1.069 | noise | 4 | 57 |
| small | `serializer_64` | base | 0.160 | 0.154 | 0.172 | 0.172 |  |  |  | 3 | 57 |
| small | `serializer_64` | unit | 0.161 | 0.155 | 0.169 | 0.169 | 1.008 | 0.922..1.072 | noise | 3 | 57 |
| small | `serializer_64` | base2 | 0.162 | 0.156 | 0.174 | 0.174 | 1.015 | 0.938..1.100 | noise | 3 | 57 |
| small | `codecs_decode` | base | 0.131 | 0.128 | 0.136 | 0.136 |  |  |  | 1 | 48 |
| small | `codecs_decode` | unit | 0.131 | 0.128 | 0.140 | 0.139 | 1.000 | 0.948..1.092 | noise | 1 | 48 |
| small | `codecs_decode` | base2 | 0.131 | 0.125 | 0.135 | 0.136 | 0.998 | 0.942..1.045 | noise | 1 | 48 |
| small | `codecs_encode` | base | 0.284 | 0.275 | 0.299 | 0.300 |  |  |  | 6 | 81 |
| small | `codecs_encode` | unit | 0.287 | 0.281 | 0.304 | 0.303 | 1.011 | 0.940..1.052 | noise | 6 | 81 |
| small | `codecs_encode` | base2 | 0.288 | 0.280 | 0.307 | 0.306 | 1.014 | 0.967..1.082 | noise | 6 | 81 |
| binary | `view` | base | 0.062 | 0.062 | 0.073 | 0.094 |  |  |  | 1 | 192 |
| binary | `view` | unit | 0.062 | 0.062 | 0.073 | 0.094 | 1.000 | 0.859..1.164 | noise | 1 | 192 |
| binary | `view` | base2 | 0.062 | 0.062 | 0.073 | 0.084 | 1.000 | 0.859..1.164 | noise | 1 | 192 |
| binary | `view_fixed` | base | 0.062 | 0.062 | 0.062 | 0.073 |  |  |  | 0 | 0 |
| binary | `view_fixed` | unit | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | base2 | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `find_view` | base | 0.042 | 0.042 | 0.042 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | unit | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.994..1.006 | noise | 0 | 0 |
| binary | `find_view` | base2 | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.994..1.006 | noise | 0 | 0 |
| binary | `view_and_find` | base | 0.073 | 0.073 | 0.083 | 0.094 |  |  |  | 1 | 192 |
| binary | `view_and_find` | unit | 0.073 | 0.073 | 0.083 | 0.094 | 1.000 | 0.877..1.140 | noise | 1 | 192 |
| binary | `view_and_find` | base2 | 0.073 | 0.073 | 0.083 | 0.094 | 1.000 | 0.877..1.140 | noise | 1 | 192 |
| binary | `events` | base | 0.115 | 0.115 | 0.125 | 0.125 |  |  |  | 1 | 48 |
| binary | `events` | unit | 0.115 | 0.115 | 0.125 | 0.125 | 1.000 | 0.916..1.092 | noise | 1 | 48 |
| binary | `events` | base2 | 0.115 | 0.115 | 0.115 | 0.125 | 0.998 | 0.916..1.002 | noise | 1 | 48 |
| binary | `events_64` | base | 24.323 | 21.917 | 26.240 | 26.239 |  |  |  | 1 | 48 |
| binary | `events_64` | unit | 24.136 | 22.885 | 25.666 | 25.771 | 0.992 | 0.890..1.110 | noise | 1 | 48 |
| binary | `events_64` | base2 | 24.312 | 22.573 | 25.656 | 25.729 | 1.000 | 0.924..1.171 | noise | 1 | 48 |
| binary | `cursor` | base | 0.125 | 0.125 | 0.136 | 0.136 |  |  |  | 0 | 0 |
| binary | `cursor` | unit | 0.125 | 0.115 | 0.135 | 0.136 | 1.000 | 0.848..1.082 | noise | 0 | 0 |
| binary | `cursor` | base2 | 0.125 | 0.125 | 0.146 | 0.146 | 1.000 | 0.923..1.166 | noise | 0 | 0 |
| binary | `parse_into` | base | 3.229 | 3.177 | 3.375 | 3.396 |  |  |  | 2 | 262192 |
| binary | `parse_into` | unit | 3.271 | 3.188 | 3.375 | 3.396 | 1.013 | 0.975..1.056 | noise | 2 | 262192 |
| binary | `parse_into` | base2 | 3.312 | 3.188 | 4.375 | 3.583 | 1.026 | 0.968..1.296 | noise | 2 | 262192 |
| binary | `cursor_typed` | base | 3.250 | 3.177 | 3.333 | 3.365 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | unit | 3.271 | 3.219 | 3.385 | 3.438 | 1.006 | 0.975..1.059 | noise | 1 | 262144 |
| binary | `cursor_typed` | base2 | 3.292 | 3.188 | 3.365 | 3.396 | 1.013 | 0.959..1.056 | noise | 1 | 262144 |
| binary | `parser_for_64` | base | 45.584 | 42.875 | 51.823 | 51.761 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | unit | 45.146 | 43.000 | 51.719 | 51.667 | 0.990 | 0.851..1.167 | noise | 15 | 589872 |
| binary | `parser_for_64` | base2 | 48.625 | 42.760 | 51.635 | 51.573 | 1.067 | 0.859..1.127 | noise | 15 | 589872 |
| binary | `project_only` | base | 3.094 | 3.021 | 3.146 | 3.177 |  |  |  | 1 | 262144 |
| binary | `project_only` | unit | 3.104 | 3.000 | 3.177 | 3.177 | 1.003 | 0.967..1.045 | noise | 1 | 262144 |
| binary | `project_only` | base2 | 3.094 | 2.990 | 3.188 | 3.198 | 1.000 | 0.950..1.045 | noise | 1 | 262144 |
| binary | `view_and_project` | base | 3.167 | 3.094 | 3.208 | 3.271 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | unit | 3.188 | 3.094 | 3.260 | 3.281 | 1.007 | 0.964..1.050 | noise | 2 | 262336 |
| binary | `view_and_project` | base2 | 3.167 | 3.073 | 3.302 | 3.333 | 1.000 | 0.974..1.047 | noise | 2 | 262336 |
| binary | `serialize` | base | 12.021 | 11.334 | 13.146 | 13.146 |  |  |  | 10 | 394039 |
| binary | `serialize` | unit | 12.364 | 11.312 | 14.406 | 14.364 | 1.029 | 0.861..1.271 | noise | 10 | 394039 |
| binary | `serialize` | base2 | 12.229 | 11.302 | 13.375 | 13.302 | 1.017 | 0.904..1.169 | noise | 10 | 394039 |
| binary | `serializer_64` | base | 17.844 | 17.448 | 19.135 | 19.177 |  |  |  | 3 | 57 |
| binary | `serializer_64` | unit | 18.646 | 17.458 | 21.489 | 21.469 | 1.045 | 0.955..1.175 | noise | 3 | 57 |
| binary | `serializer_64` | base2 | 18.385 | 17.406 | 19.594 | 19.583 | 1.030 | 0.953..1.099 | noise | 3 | 57 |
| binary | `codecs_decode` | base | 3.229 | 3.177 | 3.292 | 3.323 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | unit | 3.229 | 3.167 | 3.271 | 3.344 | 1.000 | 0.971..1.016 | noise | 2 | 262192 |
| binary | `codecs_decode` | base2 | 3.219 | 3.125 | 3.292 | 3.375 | 0.997 | 0.962..1.029 | noise | 2 | 262192 |
| binary | `codecs_encode` | base | 4.406 | 4.281 | 4.500 | 4.511 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | unit | 4.438 | 4.281 | 4.511 | 4.531 | 1.007 | 0.969..1.046 | noise | 6 | 262231 |
| binary | `codecs_encode` | base2 | 4.427 | 4.312 | 4.511 | 4.531 | 1.005 | 0.970..1.036 | noise | 6 | 262231 |
| records | `view` | base | 34.292 | 33.806 | 35.500 | 35.861 |  |  |  | 10 | 147456 |
| records | `view` | unit | 34.181 | 33.500 | 34.820 | 35.778 | 0.997 | 0.959..1.028 | noise | 10 | 147456 |
| records | `view` | base2 | 34.347 | 33.820 | 35.181 | 35.917 | 1.002 | 0.959..1.029 | noise | 10 | 147456 |
| records | `view_fixed` | base | 41.556 | 40.958 | 42.444 | 43.153 |  |  |  | 0 | 0 |
| records | `view_fixed` | unit | 41.819 | 41.000 | 43.667 | 43.667 | 1.006 | 0.977..1.053 | noise | 0 | 0 |
| records | `view_fixed` | base2 | 41.944 | 41.167 | 43.028 | 43.278 | 1.009 | 0.975..1.039 | noise | 0 | 0 |
| records | `events` | base | 65.695 | 63.278 | 69.222 | 69.278 |  |  |  | 2 | 144 |
| records | `events` | unit | 66.472 | 62.361 | 72.958 | 72.694 | 1.012 | 0.933..1.153 | noise | 2 | 144 |
| records | `events` | base2 | 65.597 | 62.680 | 70.889 | 70.764 | 0.999 | 0.941..1.117 | noise | 2 | 144 |
| records | `events_64` | base | 72.417 | 68.028 | 76.333 | 76.333 |  |  |  | 2 | 144 |
| records | `events_64` | unit | 73.333 | 69.514 | 77.306 | 77.347 | 1.013 | 0.954..1.109 | noise | 2 | 144 |
| records | `events_64` | base2 | 71.792 | 68.472 | 75.625 | 75.611 | 0.991 | 0.947..1.083 | noise | 2 | 144 |
| records | `cursor` | base | 91.236 | 85.722 | 104.306 | 101.139 |  |  |  | 0 | 0 |
| records | `cursor` | unit | 92.903 | 86.028 | 101.917 | 100.694 | 1.018 | 0.870..1.092 | noise | 0 | 0 |
| records | `cursor` | base2 | 90.986 | 87.222 | 95.653 | 97.431 | 0.997 | 0.894..1.110 | noise | 0 | 0 |
| records | `parse_into` | base | 113.014 | 110.153 | 116.111 | 117.014 |  |  |  | 19 | 77280 |
| records | `parse_into` | unit | 111.847 | 108.195 | 116.333 | 116.972 | 0.990 | 0.943..1.046 | noise | 19 | 77280 |
| records | `parse_into` | base2 | 112.305 | 107.028 | 117.319 | 118.403 | 0.994 | 0.922..1.065 | noise | 19 | 77280 |
| records | `cursor_typed` | base | 157.208 | 153.417 | 163.264 | 164.431 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | unit | 161.625 | 153.458 | 167.639 | 171.167 | 1.028 | 0.988..1.065 | noise | 17 | 77184 |
| records | `cursor_typed` | base2 | 157.250 | 154.639 | 167.958 | 168.514 | 1.000 | 0.962..1.082 | noise | 17 | 77184 |
| records | `parser_for_64` | base | 124.056 | 119.389 | 129.708 | 129.833 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | unit | 125.250 | 121.861 | 132.778 | 132.944 | 1.010 | 0.966..1.060 | noise | 19 | 77280 |
| records | `parser_for_64` | base2 | 124.333 | 121.625 | 126.417 | 127.014 | 1.002 | 0.954..1.032 | noise | 19 | 77280 |
| records | `project_only` | base | 18.055 | 17.680 | 18.570 | 18.736 |  |  |  | 1 | 32768 |
| records | `project_only` | unit | 18.222 | 17.333 | 19.764 | 19.583 | 1.009 | 0.960..1.109 | noise | 1 | 32768 |
| records | `project_only` | base2 | 18.125 | 17.708 | 19.083 | 19.014 | 1.004 | 0.966..1.079 | noise | 1 | 32768 |
| records | `view_and_project` | base | 53.042 | 51.319 | 55.500 | 55.792 |  |  |  | 11 | 147456 |
| records | `view_and_project` | unit | 54.139 | 51.069 | 56.667 | 56.972 | 1.021 | 0.939..1.095 | noise | 11 | 147456 |
| records | `view_and_project` | base2 | 53.403 | 52.153 | 55.542 | 55.875 | 1.007 | 0.954..1.050 | noise | 11 | 147456 |
| records | `serialize` | base | 98.056 | 93.639 | 103.792 | 104.236 |  |  |  | 8 | 98567 |
| records | `serialize` | unit | 97.222 | 93.333 | 104.180 | 105.236 | 0.991 | 0.952..1.074 | noise | 8 | 98567 |
| records | `serialize` | base2 | 97.917 | 93.958 | 101.569 | 102.847 | 0.999 | 0.943..1.070 | noise | 8 | 98567 |
| records | `serializer_64` | base | 104.417 | 99.139 | 109.083 | 109.222 |  |  |  | 3 | 73 |
| records | `serializer_64` | unit | 101.042 | 98.056 | 104.667 | 106.042 | 0.968 | 0.926..1.031 | noise | 3 | 73 |
| records | `serializer_64` | base2 | 102.333 | 97.278 | 105.236 | 107.306 | 0.980 | 0.931..1.041 | noise | 3 | 73 |
| records | `codecs_decode` | base | 111.389 | 109.208 | 114.778 | 116.305 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | unit | 109.889 | 104.820 | 117.181 | 117.917 | 0.987 | 0.913..1.073 | noise | 19 | 77280 |
| records | `codecs_decode` | base2 | 111.653 | 108.083 | 118.028 | 118.139 | 1.002 | 0.962..1.047 | noise | 19 | 77280 |
| records | `codecs_encode` | base | 171.444 | 165.347 | 175.417 | 175.778 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | unit | 171.542 | 167.639 | 177.083 | 177.111 | 1.001 | 0.956..1.032 | noise | 6 | 41887 |
| records | `codecs_encode` | base2 | 169.167 | 163.139 | 174.514 | 175.111 | 0.987 | 0.930..1.049 | noise | 6 | 41887 |
