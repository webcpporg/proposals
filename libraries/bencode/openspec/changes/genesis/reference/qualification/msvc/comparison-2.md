# Native Bencode comparison against base

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | base | 0.072 | 0.064 | 0.078 | 0.080 |  |  |  | 1 | 144 |
| small | `view` | final | 0.073 | 0.065 | 0.078 | 0.079 | 1.008 | 0.856..1.162 | noise | 1 | 144 |
| small | `view` | base2 | 0.072 | 0.064 | 0.078 | 0.078 | 0.998 | 0.852..1.144 | noise | 1 | 144 |
| small | `view_fixed` | base | 0.066 | 0.058 | 0.070 | 0.071 |  |  |  | 0 | 0 |
| small | `view_fixed` | final | 0.058 | 0.049 | 0.061 | 0.062 | 0.873 | 0.711..0.977 | noise | 0 | 0 |
| small | `view_fixed` | base2 | 0.066 | 0.058 | 0.071 | 0.070 | 0.996 | 0.846..1.141 | noise | 0 | 0 |
| small | `find_view` | base | 0.040 | 0.036 | 0.043 | 0.043 |  |  |  | 0 | 0 |
| small | `find_view` | final | 0.041 | 0.035 | 0.043 | 0.043 | 1.007 | 0.816..1.128 | noise | 0 | 0 |
| small | `find_view` | base2 | 0.040 | 0.037 | 0.044 | 0.044 | 0.997 | 0.859..1.146 | noise | 0 | 0 |
| small | `view_and_find` | base | 0.084 | 0.076 | 0.093 | 0.093 |  |  |  | 1 | 144 |
| small | `view_and_find` | final | 0.088 | 0.076 | 0.096 | 0.095 | 1.045 | 0.816..1.217 | noise | 1 | 144 |
| small | `view_and_find` | base2 | 0.084 | 0.076 | 0.094 | 0.094 | 1.005 | 0.841..1.190 | noise | 1 | 144 |
| small | `events` | base | 0.112 | 0.104 | 0.128 | 0.127 |  |  |  | 1 | 48 |
| small | `events` | final | 0.111 | 0.103 | 0.129 | 0.130 | 0.985 | 0.885..1.204 | noise | 1 | 48 |
| small | `events` | base2 | 0.112 | 0.104 | 0.122 | 0.124 | 0.999 | 0.858..1.097 | noise | 1 | 48 |
| small | `events_64` | base | 0.114 | 0.106 | 0.126 | 0.126 |  |  |  | 1 | 48 |
| small | `events_64` | final | 0.112 | 0.102 | 0.127 | 0.126 | 0.980 | 0.896..1.148 | noise | 1 | 48 |
| small | `events_64` | base2 | 0.113 | 0.103 | 0.124 | 0.122 | 0.988 | 0.857..1.135 | noise | 1 | 48 |
| small | `cursor` | base | 0.126 | 0.113 | 0.161 | 0.141 |  |  |  | 0 | 0 |
| small | `cursor` | final | 0.118 | 0.109 | 0.138 | 0.138 | 0.937 | 0.723..1.115 | noise | 0 | 0 |
| small | `cursor` | base2 | 0.128 | 0.112 | 0.139 | 0.138 | 1.014 | 0.742..1.202 | noise | 0 | 0 |
| small | `parse_into` | base | 0.156 | 0.148 | 0.164 | 0.166 |  |  |  | 1 | 48 |
| small | `parse_into` | final | 0.154 | 0.139 | 0.166 | 0.167 | 0.988 | 0.876..1.118 | noise | 1 | 48 |
| small | `parse_into` | base2 | 0.156 | 0.146 | 0.177 | 0.169 | 1.002 | 0.932..1.137 | noise | 1 | 48 |
| small | `cursor_typed` | base | 0.200 | 0.189 | 0.246 | 0.227 |  |  |  | 0 | 0 |
| small | `cursor_typed` | final | 0.198 | 0.185 | 0.231 | 0.229 | 0.993 | 0.914..1.147 | noise | 0 | 0 |
| small | `cursor_typed` | base2 | 0.199 | 0.184 | 0.215 | 0.216 | 0.998 | 0.791..1.079 | noise | 0 | 0 |
| small | `parser_for_64` | base | 0.157 | 0.146 | 0.170 | 0.172 |  |  |  | 1 | 48 |
| small | `parser_for_64` | final | 0.147 | 0.138 | 0.157 | 0.158 | 0.942 | 0.854..1.032 | noise | 1 | 48 |
| small | `parser_for_64` | base2 | 0.156 | 0.145 | 0.175 | 0.170 | 0.998 | 0.888..1.139 | noise | 1 | 48 |
| small | `project_only` | base | 0.022 | 0.020 | 0.023 | 0.023 |  |  |  | 0 | 0 |
| small | `project_only` | final | 0.022 | 0.020 | 0.023 | 0.024 | 1.000 | 0.873..1.087 | noise | 0 | 0 |
| small | `project_only` | base2 | 0.022 | 0.020 | 0.024 | 0.024 | 1.007 | 0.904..1.129 | noise | 0 | 0 |
| small | `view_and_project` | base | 0.090 | 0.086 | 0.101 | 0.103 |  |  |  | 1 | 144 |
| small | `view_and_project` | final | 0.091 | 0.083 | 0.099 | 0.100 | 1.015 | 0.844..1.113 | noise | 1 | 144 |
| small | `view_and_project` | base2 | 0.091 | 0.085 | 0.100 | 0.101 | 1.011 | 0.900..1.126 | noise | 1 | 144 |
| small | `serialize` | base | 0.220 | 0.211 | 0.239 | 0.243 |  |  |  | 4 | 57 |
| small | `serialize` | final | 0.223 | 0.208 | 0.238 | 0.258 | 1.015 | 0.877..1.085 | noise | 4 | 57 |
| small | `serialize` | base2 | 0.219 | 0.204 | 0.245 | 0.246 | 0.996 | 0.917..1.111 | noise | 4 | 57 |
| small | `serializer_64` | base | 0.195 | 0.181 | 0.208 | 0.209 |  |  |  | 3 | 57 |
| small | `serializer_64` | final | 0.198 | 0.185 | 0.233 | 0.217 | 1.015 | 0.956..1.181 | noise | 3 | 57 |
| small | `serializer_64` | base2 | 0.192 | 0.180 | 0.210 | 0.210 | 0.983 | 0.912..1.153 | noise | 3 | 57 |
| small | `codecs_decode` | base | 0.156 | 0.146 | 0.170 | 0.171 |  |  |  | 1 | 48 |
| small | `codecs_decode` | final | 0.157 | 0.140 | 0.176 | 0.170 | 1.006 | 0.914..1.171 | noise | 1 | 48 |
| small | `codecs_decode` | base2 | 0.156 | 0.145 | 0.173 | 0.171 | 1.001 | 0.888..1.119 | noise | 1 | 48 |
| small | `codecs_encode` | base | 0.351 | 0.326 | 0.383 | 0.385 |  |  |  | 6 | 81 |
| small | `codecs_encode` | final | 0.357 | 0.326 | 0.416 | 0.416 | 1.017 | 0.914..1.197 | noise | 6 | 81 |
| small | `codecs_encode` | base2 | 0.346 | 0.323 | 0.376 | 0.380 | 0.987 | 0.919..1.142 | noise | 6 | 81 |
| binary | `view` | base | 0.083 | 0.073 | 0.094 | 0.115 |  |  |  | 1 | 192 |
| binary | `view` | final | 0.083 | 0.073 | 0.094 | 0.115 | 1.000 | 0.779..1.284 | noise | 1 | 192 |
| binary | `view` | base2 | 0.073 | 0.073 | 0.094 | 0.115 | 0.877 | 0.779..1.144 | noise | 1 | 192 |
| binary | `view_fixed` | base | 0.073 | 0.073 | 0.084 | 0.094 |  |  |  | 0 | 0 |
| binary | `view_fixed` | final | 0.062 | 0.062 | 0.073 | 0.084 | 0.856 | 0.749..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | base2 | 0.073 | 0.073 | 0.083 | 0.094 | 1.000 | 0.874..1.140 | noise | 0 | 0 |
| binary | `find_view` | base | 0.052 | 0.042 | 0.052 | 0.062 |  |  |  | 0 | 0 |
| binary | `find_view` | final | 0.052 | 0.042 | 0.052 | 0.073 | 1.000 | 0.803..1.246 | noise | 0 | 0 |
| binary | `find_view` | base2 | 0.052 | 0.042 | 0.062 | 0.073 | 1.000 | 0.803..1.497 | noise | 0 | 0 |
| binary | `view_and_find` | base | 0.094 | 0.083 | 0.104 | 0.125 |  |  |  | 1 | 192 |
| binary | `view_and_find` | final | 0.094 | 0.083 | 0.115 | 0.125 | 1.000 | 0.891..1.246 | noise | 1 | 192 |
| binary | `view_and_find` | base2 | 0.094 | 0.083 | 0.125 | 0.136 | 1.000 | 0.803..1.333 | noise | 1 | 192 |
| binary | `events` | base | 0.136 | 0.125 | 0.146 | 0.167 |  |  |  | 1 | 48 |
| binary | `events` | final | 0.136 | 0.125 | 0.156 | 0.167 | 1.000 | 0.858..1.168 | noise | 1 | 48 |
| binary | `events` | base2 | 0.136 | 0.125 | 0.167 | 0.167 | 1.000 | 0.858..1.250 | noise | 1 | 48 |
| binary | `events_64` | base | 29.125 | 25.729 | 32.323 | 33.396 |  |  |  | 1 | 48 |
| binary | `events_64` | final | 29.125 | 25.427 | 31.094 | 31.531 | 1.000 | 0.833..1.121 | noise | 1 | 48 |
| binary | `events_64` | base2 | 28.385 | 25.125 | 33.864 | 31.844 | 0.975 | 0.859..1.194 | noise | 1 | 48 |
| binary | `cursor` | base | 0.146 | 0.135 | 0.198 | 0.188 |  |  |  | 0 | 0 |
| binary | `cursor` | final | 0.146 | 0.125 | 0.156 | 0.167 | 0.998 | 0.684..1.153 | noise | 0 | 0 |
| binary | `cursor` | base2 | 0.146 | 0.136 | 0.250 | 0.177 | 0.998 | 0.789..1.715 | noise | 0 | 0 |
| binary | `parse_into` | base | 4.073 | 3.531 | 6.604 | 5.062 |  |  |  | 2 | 262192 |
| binary | `parse_into` | final | 4.031 | 3.552 | 5.073 | 4.833 | 0.990 | 0.617..1.214 | noise | 2 | 262192 |
| binary | `parse_into` | base2 | 4.094 | 3.698 | 5.042 | 4.896 | 1.005 | 0.587..1.130 | noise | 2 | 262192 |
| binary | `cursor_typed` | base | 4.042 | 3.781 | 4.698 | 4.594 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | final | 4.052 | 3.531 | 4.614 | 4.625 | 1.003 | 0.772..1.220 | noise | 1 | 262144 |
| binary | `cursor_typed` | base2 | 4.094 | 3.688 | 4.489 | 4.604 | 1.013 | 0.851..1.144 | noise | 1 | 262144 |
| binary | `parser_for_64` | base | 58.125 | 53.312 | 65.510 | 67.250 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | final | 59.229 | 52.469 | 65.208 | 66.188 | 1.019 | 0.873..1.137 | noise | 15 | 589872 |
| binary | `parser_for_64` | base2 | 58.198 | 52.511 | 64.656 | 71.167 | 1.001 | 0.907..1.183 | noise | 15 | 589872 |
| binary | `project_only` | base | 3.740 | 3.417 | 4.448 | 4.552 |  |  |  | 1 | 262144 |
| binary | `project_only` | final | 3.802 | 3.365 | 4.583 | 4.521 | 1.017 | 0.872..1.240 | noise | 1 | 262144 |
| binary | `project_only` | base2 | 3.771 | 3.458 | 4.094 | 4.406 | 1.008 | 0.813..1.133 | noise | 1 | 262144 |
| binary | `view_and_project` | base | 3.781 | 3.573 | 4.729 | 4.750 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | final | 3.969 | 3.562 | 4.573 | 4.750 | 1.050 | 0.877..1.177 | noise | 2 | 262336 |
| binary | `view_and_project` | base2 | 3.896 | 3.500 | 4.375 | 4.542 | 1.030 | 0.800..1.213 | noise | 2 | 262336 |
| binary | `serialize` | base | 16.094 | 12.927 | 17.854 | 17.511 |  |  |  | 10 | 394039 |
| binary | `serialize` | final | 16.510 | 13.917 | 18.438 | 18.427 | 1.026 | 0.831..1.197 | noise | 10 | 394039 |
| binary | `serialize` | base2 | 15.834 | 13.802 | 19.271 | 17.938 | 0.984 | 0.847..1.292 | noise | 10 | 394039 |
| binary | `serializer_64` | base | 21.250 | 19.677 | 22.177 | 22.646 |  |  |  | 3 | 57 |
| binary | `serializer_64` | final | 22.261 | 20.219 | 24.146 | 24.198 | 1.048 | 0.966..1.156 | noise | 3 | 57 |
| binary | `serializer_64` | base2 | 21.562 | 19.802 | 23.323 | 23.812 | 1.015 | 0.902..1.139 | noise | 3 | 57 |
| binary | `codecs_decode` | base | 3.938 | 3.604 | 4.479 | 4.604 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | final | 3.948 | 3.583 | 4.698 | 4.865 | 1.003 | 0.856..1.129 | noise | 2 | 262192 |
| binary | `codecs_decode` | base2 | 3.948 | 3.625 | 4.969 | 4.917 | 1.003 | 0.891..1.211 | noise | 2 | 262192 |
| binary | `codecs_encode` | base | 5.375 | 4.802 | 6.167 | 6.073 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | final | 5.406 | 4.927 | 6.052 | 6.135 | 1.006 | 0.896..1.143 | noise | 6 | 262231 |
| binary | `codecs_encode` | base2 | 5.469 | 4.646 | 6.417 | 6.208 | 1.017 | 0.821..1.300 | noise | 6 | 262231 |
| records | `view` | base | 40.500 | 37.250 | 43.389 | 43.555 |  |  |  | 10 | 147456 |
| records | `view` | final | 41.653 | 38.820 | 53.153 | 47.014 | 1.028 | 0.902..1.427 | noise | 10 | 147456 |
| records | `view` | base2 | 40.694 | 38.708 | 43.875 | 45.028 | 1.005 | 0.939..1.109 | noise | 10 | 147456 |
| records | `view_fixed` | base | 49.458 | 46.333 | 52.639 | 54.556 |  |  |  | 0 | 0 |
| records | `view_fixed` | final | 49.264 | 46.042 | 54.806 | 59.569 | 0.996 | 0.893..1.061 | noise | 0 | 0 |
| records | `view_fixed` | base2 | 49.306 | 46.069 | 66.903 | 64.931 | 0.997 | 0.917..1.317 | noise | 0 | 0 |
| records | `events` | base | 78.736 | 72.194 | 83.736 | 84.139 |  |  |  | 2 | 144 |
| records | `events` | final | 78.736 | 70.806 | 85.944 | 86.653 | 1.000 | 0.896..1.121 | noise | 2 | 144 |
| records | `events` | base2 | 77.250 | 72.778 | 87.820 | 89.028 | 0.981 | 0.875..1.132 | noise | 2 | 144 |
| records | `events_64` | base | 85.333 | 79.875 | 91.861 | 93.805 |  |  |  | 2 | 144 |
| records | `events_64` | final | 86.514 | 78.778 | 91.778 | 94.889 | 1.014 | 0.930..1.114 | noise | 2 | 144 |
| records | `events_64` | base2 | 84.833 | 80.528 | 89.653 | 92.056 | 0.994 | 0.915..1.095 | noise | 2 | 144 |
| records | `cursor` | base | 106.583 | 97.500 | 119.194 | 120.764 |  |  |  | 0 | 0 |
| records | `cursor` | final | 105.181 | 97.292 | 114.014 | 115.778 | 0.987 | 0.856..1.157 | noise | 0 | 0 |
| records | `cursor` | base2 | 106.125 | 100.125 | 123.111 | 122.986 | 0.996 | 0.888..1.206 | noise | 0 | 0 |
| records | `parse_into` | base | 135.500 | 126.958 | 147.708 | 150.847 |  |  |  | 19 | 77280 |
| records | `parse_into` | final | 135.792 | 127.889 | 150.236 | 152.931 | 1.002 | 0.912..1.114 | noise | 19 | 77280 |
| records | `parse_into` | base2 | 135.528 | 119.583 | 148.861 | 149.847 | 1.000 | 0.908..1.095 | noise | 19 | 77280 |
| records | `cursor_typed` | base | 189.014 | 173.667 | 211.153 | 211.958 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | final | 190.069 | 175.653 | 205.778 | 210.361 | 1.006 | 0.890..1.150 | noise | 17 | 77184 |
| records | `cursor_typed` | base2 | 189.819 | 177.958 | 206.083 | 210.639 | 1.004 | 0.926..1.100 | noise | 17 | 77184 |
| records | `parser_for_64` | base | 150.583 | 142.819 | 160.528 | 173.167 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | final | 152.736 | 141.264 | 163.472 | 167.806 | 1.014 | 0.897..1.083 | noise | 19 | 77280 |
| records | `parser_for_64` | base2 | 152.097 | 140.028 | 165.931 | 169.292 | 1.010 | 0.912..1.115 | noise | 19 | 77280 |
| records | `project_only` | base | 21.792 | 20.250 | 24.819 | 25.069 |  |  |  | 1 | 32768 |
| records | `project_only` | final | 22.056 | 19.250 | 26.597 | 26.625 | 1.012 | 0.859..1.242 | noise | 1 | 32768 |
| records | `project_only` | base2 | 22.292 | 20.320 | 29.847 | 29.208 | 1.023 | 0.854..1.412 | noise | 1 | 32768 |
| records | `view_and_project` | base | 64.847 | 57.611 | 68.944 | 73.056 |  |  |  | 11 | 147456 |
| records | `view_and_project` | final | 65.028 | 57.792 | 70.125 | 72.722 | 1.003 | 0.838..1.131 | noise | 11 | 147456 |
| records | `view_and_project` | base2 | 65.389 | 56.708 | 70.708 | 73.472 | 1.008 | 0.894..1.129 | noise | 11 | 147456 |
| records | `serialize` | base | 119.097 | 109.764 | 123.347 | 129.000 |  |  |  | 8 | 98567 |
| records | `serialize` | final | 120.778 | 110.389 | 129.611 | 133.070 | 1.014 | 0.908..1.167 | noise | 8 | 98567 |
| records | `serialize` | base2 | 119.931 | 111.972 | 128.444 | 133.681 | 1.007 | 0.925..1.104 | noise | 8 | 98567 |
| records | `serializer_64` | base | 124.389 | 116.417 | 135.681 | 138.806 |  |  |  | 3 | 73 |
| records | `serializer_64` | final | 125.903 | 116.847 | 135.875 | 137.444 | 1.012 | 0.901..1.132 | noise | 3 | 73 |
| records | `serializer_64` | base2 | 124.278 | 114.958 | 134.764 | 135.611 | 0.999 | 0.933..1.085 | noise | 3 | 73 |
| records | `codecs_decode` | base | 132.722 | 124.111 | 145.694 | 148.792 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | final | 135.917 | 124.528 | 144.056 | 147.472 | 1.024 | 0.901..1.124 | noise | 19 | 77280 |
| records | `codecs_decode` | base2 | 135.847 | 119.986 | 146.681 | 150.792 | 1.024 | 0.903..1.129 | noise | 19 | 77280 |
| records | `codecs_encode` | base | 206.264 | 194.292 | 223.250 | 230.292 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | final | 207.944 | 194.667 | 220.833 | 227.625 | 1.008 | 0.907..1.067 | noise | 6 | 41887 |
| records | `codecs_encode` | base2 | 207.222 | 185.028 | 216.819 | 229.180 | 1.005 | 0.909..1.087 | noise | 6 | 41887 |
