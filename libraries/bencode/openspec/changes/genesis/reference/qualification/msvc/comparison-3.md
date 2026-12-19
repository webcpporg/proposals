# Native Bencode comparison against base

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | base | 0.061 | 0.058 | 0.075 | 0.067 |  |  |  | 1 | 144 |
| small | `view` | final | 0.061 | 0.060 | 0.070 | 0.067 | 1.007 | 0.833..1.133 | noise | 1 | 144 |
| small | `view` | base2 | 0.061 | 0.059 | 0.064 | 0.065 | 1.007 | 0.816..1.087 | noise | 1 | 144 |
| small | `view_fixed` | base | 0.056 | 0.054 | 0.069 | 0.060 |  |  |  | 0 | 0 |
| small | `view_fixed` | final | 0.048 | 0.047 | 0.051 | 0.051 | 0.847 | 0.713..0.921 | faster | 0 | 0 |
| small | `view_fixed` | base2 | 0.056 | 0.054 | 0.058 | 0.059 | 0.988 | 0.800..1.061 | noise | 0 | 0 |
| small | `find_view` | base | 0.035 | 0.033 | 0.042 | 0.038 |  |  |  | 0 | 0 |
| small | `find_view` | final | 0.034 | 0.033 | 0.038 | 0.037 | 0.992 | 0.800..1.120 | noise | 0 | 0 |
| small | `find_view` | base2 | 0.034 | 0.033 | 0.037 | 0.037 | 0.996 | 0.780..1.093 | noise | 0 | 0 |
| small | `view_and_find` | base | 0.070 | 0.067 | 0.092 | 0.077 |  |  |  | 1 | 144 |
| small | `view_and_find` | final | 0.071 | 0.067 | 0.080 | 0.077 | 1.014 | 0.798..1.143 | noise | 1 | 144 |
| small | `view_and_find` | base2 | 0.070 | 0.067 | 0.076 | 0.076 | 1.004 | 0.750..1.126 | noise | 1 | 144 |
| small | `events` | base | 0.099 | 0.092 | 0.114 | 0.112 |  |  |  | 1 | 48 |
| small | `events` | final | 0.099 | 0.094 | 0.107 | 0.109 | 1.006 | 0.851..1.125 | noise | 1 | 48 |
| small | `events` | base2 | 0.098 | 0.090 | 0.106 | 0.107 | 0.994 | 0.867..1.083 | noise | 1 | 48 |
| small | `events_64` | base | 0.098 | 0.092 | 0.117 | 0.115 |  |  |  | 1 | 48 |
| small | `events_64` | final | 0.098 | 0.091 | 0.107 | 0.105 | 1.000 | 0.819..1.156 | noise | 1 | 48 |
| small | `events_64` | base2 | 0.097 | 0.089 | 0.106 | 0.106 | 0.993 | 0.802..1.099 | noise | 1 | 48 |
| small | `cursor` | base | 0.114 | 0.107 | 0.127 | 0.121 |  |  |  | 0 | 0 |
| small | `cursor` | final | 0.110 | 0.106 | 0.118 | 0.117 | 0.965 | 0.838..1.076 | noise | 0 | 0 |
| small | `cursor` | base2 | 0.114 | 0.109 | 0.119 | 0.119 | 1.002 | 0.870..1.057 | noise | 0 | 0 |
| small | `parse_into` | base | 0.135 | 0.128 | 0.156 | 0.144 |  |  |  | 1 | 48 |
| small | `parse_into` | final | 0.133 | 0.128 | 0.144 | 0.141 | 0.985 | 0.885..1.066 | noise | 1 | 48 |
| small | `parse_into` | base2 | 0.135 | 0.131 | 0.142 | 0.142 | 0.996 | 0.880..1.051 | noise | 1 | 48 |
| small | `cursor_typed` | base | 0.177 | 0.169 | 0.202 | 0.185 |  |  |  | 0 | 0 |
| small | `cursor_typed` | final | 0.175 | 0.166 | 0.184 | 0.185 | 0.991 | 0.871..1.068 | noise | 0 | 0 |
| small | `cursor_typed` | base2 | 0.177 | 0.169 | 0.198 | 0.187 | 0.998 | 0.846..1.110 | noise | 0 | 0 |
| small | `parser_for_64` | base | 0.136 | 0.128 | 0.158 | 0.154 |  |  |  | 1 | 48 |
| small | `parser_for_64` | final | 0.127 | 0.121 | 0.133 | 0.135 | 0.938 | 0.832..1.018 | noise | 1 | 48 |
| small | `parser_for_64` | base2 | 0.136 | 0.128 | 0.141 | 0.143 | 1.001 | 0.868..1.073 | noise | 1 | 48 |
| small | `project_only` | base | 0.019 | 0.018 | 0.021 | 0.021 |  |  |  | 0 | 0 |
| small | `project_only` | final | 0.019 | 0.018 | 0.021 | 0.021 | 1.000 | 0.894..1.113 | noise | 0 | 0 |
| small | `project_only` | base2 | 0.019 | 0.018 | 0.020 | 0.021 | 1.000 | 0.921..1.085 | noise | 0 | 0 |
| small | `view_and_project` | base | 0.078 | 0.075 | 0.089 | 0.085 |  |  |  | 1 | 144 |
| small | `view_and_project` | final | 0.079 | 0.075 | 0.089 | 0.086 | 1.007 | 0.897..1.148 | noise | 1 | 144 |
| small | `view_and_project` | base2 | 0.077 | 0.074 | 0.082 | 0.082 | 0.981 | 0.857..1.062 | noise | 1 | 144 |
| small | `serialize` | base | 0.188 | 0.180 | 0.223 | 0.209 |  |  |  | 4 | 57 |
| small | `serialize` | final | 0.193 | 0.185 | 0.206 | 0.207 | 1.027 | 0.873..1.091 | noise | 4 | 57 |
| small | `serialize` | base2 | 0.190 | 0.179 | 0.197 | 0.201 | 1.009 | 0.821..1.053 | noise | 4 | 57 |
| small | `serializer_64` | base | 0.168 | 0.157 | 0.200 | 0.181 |  |  |  | 3 | 57 |
| small | `serializer_64` | final | 0.173 | 0.164 | 0.183 | 0.184 | 1.028 | 0.846..1.118 | noise | 3 | 57 |
| small | `serializer_64` | base2 | 0.167 | 0.157 | 0.174 | 0.176 | 0.994 | 0.809..1.067 | noise | 3 | 57 |
| small | `codecs_decode` | base | 0.135 | 0.127 | 0.156 | 0.144 |  |  |  | 1 | 48 |
| small | `codecs_decode` | final | 0.135 | 0.127 | 0.150 | 0.143 | 1.003 | 0.880..1.120 | noise | 1 | 48 |
| small | `codecs_decode` | base2 | 0.133 | 0.125 | 0.138 | 0.140 | 0.989 | 0.862..1.061 | noise | 1 | 48 |
| small | `codecs_encode` | base | 0.300 | 0.288 | 0.362 | 0.318 |  |  |  | 6 | 81 |
| small | `codecs_encode` | final | 0.306 | 0.289 | 0.342 | 0.326 | 1.020 | 0.852..1.109 | noise | 6 | 81 |
| small | `codecs_encode` | base2 | 0.299 | 0.281 | 0.311 | 0.312 | 0.996 | 0.819..1.054 | noise | 6 | 81 |
| binary | `view` | base | 0.062 | 0.062 | 0.084 | 0.094 |  |  |  | 1 | 192 |
| binary | `view` | final | 0.073 | 0.062 | 0.073 | 0.094 | 1.164 | 0.749..1.168 | noise | 1 | 192 |
| binary | `view` | base2 | 0.062 | 0.062 | 0.073 | 0.094 | 1.000 | 0.749..1.168 | noise | 1 | 192 |
| binary | `view_fixed` | base | 0.062 | 0.062 | 0.083 | 0.083 |  |  |  | 0 | 0 |
| binary | `view_fixed` | final | 0.052 | 0.052 | 0.062 | 0.073 | 0.836 | 0.628..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | base2 | 0.062 | 0.062 | 0.073 | 0.083 | 1.000 | 0.751..1.164 | noise | 0 | 0 |
| binary | `find_view` | base | 0.042 | 0.042 | 0.052 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | final | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.803..1.006 | noise | 0 | 0 |
| binary | `find_view` | base2 | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 0.803..1.006 | noise | 0 | 0 |
| binary | `view_and_find` | base | 0.083 | 0.073 | 0.104 | 0.104 |  |  |  | 1 | 192 |
| binary | `view_and_find` | final | 0.083 | 0.073 | 0.094 | 0.104 | 1.000 | 0.799..1.140 | noise | 1 | 192 |
| binary | `view_and_find` | base2 | 0.083 | 0.073 | 0.083 | 0.104 | 1.000 | 0.799..1.140 | noise | 1 | 192 |
| binary | `events` | base | 0.115 | 0.115 | 0.156 | 0.146 |  |  |  | 1 | 48 |
| binary | `events` | final | 0.125 | 0.115 | 0.125 | 0.146 | 1.089 | 0.800..1.092 | noise | 1 | 48 |
| binary | `events` | base2 | 0.115 | 0.115 | 0.136 | 0.146 | 1.000 | 0.734..1.092 | noise | 1 | 48 |
| binary | `events_64` | base | 25.396 | 22.792 | 27.688 | 27.219 |  |  |  | 1 | 48 |
| binary | `events_64` | final | 24.886 | 22.375 | 25.990 | 26.490 | 0.980 | 0.864..1.120 | noise | 1 | 48 |
| binary | `events_64` | base2 | 25.427 | 22.875 | 27.594 | 27.354 | 1.001 | 0.882..1.135 | noise | 1 | 48 |
| binary | `cursor` | base | 0.125 | 0.125 | 0.156 | 0.156 |  |  |  | 0 | 0 |
| binary | `cursor` | final | 0.125 | 0.115 | 0.136 | 0.146 | 1.000 | 0.800..1.082 | noise | 0 | 0 |
| binary | `cursor` | base2 | 0.125 | 0.125 | 0.136 | 0.146 | 1.000 | 0.800..1.084 | noise | 0 | 0 |
| binary | `parse_into` | base | 3.385 | 3.250 | 4.583 | 3.615 |  |  |  | 2 | 262192 |
| binary | `parse_into` | final | 3.396 | 3.208 | 3.625 | 3.594 | 1.003 | 0.750..1.094 | noise | 2 | 262192 |
| binary | `parse_into` | base2 | 3.396 | 3.208 | 3.500 | 3.552 | 1.003 | 0.705..1.057 | noise | 2 | 262192 |
| binary | `cursor_typed` | base | 3.354 | 3.219 | 4.417 | 3.594 |  |  |  | 1 | 262144 |
| binary | `cursor_typed` | final | 3.375 | 3.208 | 3.510 | 3.573 | 1.006 | 0.790..1.055 | noise | 1 | 262144 |
| binary | `cursor_typed` | base2 | 3.365 | 3.208 | 3.479 | 3.531 | 1.003 | 0.743..1.062 | noise | 1 | 262144 |
| binary | `parser_for_64` | base | 45.479 | 43.323 | 63.573 | 47.864 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | final | 45.656 | 44.052 | 48.281 | 47.781 | 1.004 | 0.722..1.064 | noise | 15 | 589872 |
| binary | `parser_for_64` | base2 | 45.636 | 42.886 | 46.709 | 47.156 | 1.003 | 0.721..1.056 | noise | 15 | 589872 |
| binary | `project_only` | base | 3.156 | 3.021 | 4.385 | 3.375 |  |  |  | 1 | 262144 |
| binary | `project_only` | final | 3.156 | 3.031 | 3.344 | 3.333 | 1.000 | 0.720..1.056 | noise | 1 | 262144 |
| binary | `project_only` | base2 | 3.177 | 3.021 | 3.302 | 3.333 | 1.007 | 0.701..1.061 | noise | 1 | 262144 |
| binary | `view_and_project` | base | 3.250 | 3.104 | 4.667 | 3.792 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | final | 3.271 | 3.125 | 3.406 | 3.479 | 1.006 | 0.712..1.081 | noise | 2 | 262336 |
| binary | `view_and_project` | base2 | 3.271 | 3.094 | 3.396 | 3.458 | 1.006 | 0.701..1.052 | noise | 2 | 262336 |
| binary | `serialize` | base | 11.864 | 11.386 | 17.073 | 12.604 |  |  |  | 10 | 394039 |
| binary | `serialize` | final | 12.052 | 11.281 | 13.281 | 13.229 | 1.016 | 0.711..1.165 | noise | 10 | 394039 |
| binary | `serialize` | base2 | 11.760 | 11.438 | 12.427 | 12.448 | 0.991 | 0.694..1.043 | noise | 10 | 394039 |
| binary | `serializer_64` | base | 18.521 | 17.552 | 22.604 | 21.562 |  |  |  | 3 | 57 |
| binary | `serializer_64` | final | 19.333 | 18.375 | 20.802 | 20.781 | 1.044 | 0.835..1.126 | noise | 3 | 57 |
| binary | `serializer_64` | base2 | 18.562 | 17.562 | 21.625 | 20.375 | 1.002 | 0.837..1.185 | noise | 3 | 57 |
| binary | `codecs_decode` | base | 3.333 | 3.177 | 4.458 | 3.615 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | final | 3.344 | 3.167 | 3.469 | 3.510 | 1.003 | 0.759..1.075 | noise | 2 | 262192 |
| binary | `codecs_decode` | base2 | 3.302 | 3.167 | 3.438 | 3.490 | 0.991 | 0.748..1.061 | noise | 2 | 262192 |
| binary | `codecs_encode` | base | 4.521 | 4.333 | 6.239 | 4.854 |  |  |  | 6 | 262231 |
| binary | `codecs_encode` | final | 4.531 | 4.333 | 4.729 | 4.761 | 1.002 | 0.735..1.061 | noise | 6 | 262231 |
| binary | `codecs_encode` | base2 | 4.511 | 4.312 | 4.729 | 4.739 | 0.998 | 0.725..1.040 | noise | 6 | 262231 |
| records | `view` | base | 34.625 | 33.681 | 43.250 | 36.639 |  |  |  | 10 | 147456 |
| records | `view` | final | 35.361 | 34.500 | 37.458 | 37.389 | 1.021 | 0.798..1.083 | noise | 10 | 147456 |
| records | `view` | base2 | 34.708 | 33.556 | 35.583 | 36.319 | 1.002 | 0.805..1.029 | noise | 10 | 147456 |
| records | `view_fixed` | base | 42.764 | 40.736 | 50.681 | 46.236 |  |  |  | 0 | 0 |
| records | `view_fixed` | final | 42.208 | 40.875 | 44.125 | 44.167 | 0.987 | 0.826..1.058 | noise | 0 | 0 |
| records | `view_fixed` | base2 | 42.722 | 40.917 | 44.486 | 44.722 | 0.999 | 0.843..1.050 | noise | 0 | 0 |
| records | `events` | base | 67.694 | 63.847 | 82.917 | 73.347 |  |  |  | 2 | 144 |
| records | `events` | final | 68.403 | 63.445 | 73.042 | 72.444 | 1.010 | 0.786..1.098 | noise | 2 | 144 |
| records | `events` | base2 | 68.486 | 63.389 | 72.819 | 73.069 | 1.012 | 0.811..1.112 | noise | 2 | 144 |
| records | `events_64` | base | 74.625 | 71.417 | 90.319 | 80.819 |  |  |  | 2 | 144 |
| records | `events_64` | final | 74.500 | 70.333 | 77.333 | 79.431 | 0.998 | 0.802..1.080 | noise | 2 | 144 |
| records | `events_64` | base2 | 74.070 | 70.389 | 79.417 | 79.167 | 0.993 | 0.820..1.059 | noise | 2 | 144 |
| records | `cursor` | base | 95.195 | 90.555 | 113.264 | 102.667 |  |  |  | 0 | 0 |
| records | `cursor` | final | 93.639 | 86.555 | 97.444 | 98.347 | 0.984 | 0.787..1.048 | noise | 0 | 0 |
| records | `cursor` | base2 | 94.208 | 91.208 | 101.736 | 101.889 | 0.990 | 0.828..1.105 | noise | 0 | 0 |
| records | `parse_into` | base | 113.889 | 107.167 | 133.444 | 122.875 |  |  |  | 19 | 77280 |
| records | `parse_into` | final | 115.403 | 108.694 | 121.347 | 121.458 | 1.013 | 0.863..1.090 | noise | 19 | 77280 |
| records | `parse_into` | base2 | 114.792 | 109.694 | 123.153 | 123.472 | 1.008 | 0.856..1.079 | noise | 19 | 77280 |
| records | `cursor_typed` | base | 166.556 | 156.930 | 186.292 | 180.139 |  |  |  | 17 | 77184 |
| records | `cursor_typed` | final | 165.500 | 155.000 | 172.180 | 174.375 | 0.994 | 0.923..1.068 | noise | 17 | 77184 |
| records | `cursor_typed` | base2 | 164.847 | 157.014 | 173.042 | 174.875 | 0.990 | 0.886..1.063 | noise | 17 | 77184 |
| records | `parser_for_64` | base | 128.305 | 121.917 | 157.514 | 146.889 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | final | 129.917 | 125.153 | 135.625 | 135.694 | 1.013 | 0.832..1.071 | noise | 19 | 77280 |
| records | `parser_for_64` | base2 | 128.472 | 122.583 | 137.583 | 136.056 | 1.001 | 0.814..1.065 | noise | 19 | 77280 |
| records | `project_only` | base | 18.708 | 17.764 | 25.097 | 19.722 |  |  |  | 1 | 32768 |
| records | `project_only` | final | 18.875 | 17.931 | 19.611 | 19.708 | 1.009 | 0.757..1.087 | noise | 1 | 32768 |
| records | `project_only` | base2 | 18.847 | 17.708 | 19.347 | 19.569 | 1.007 | 0.758..1.078 | noise | 1 | 32768 |
| records | `view_and_project` | base | 54.736 | 52.306 | 61.375 | 59.222 |  |  |  | 11 | 147456 |
| records | `view_and_project` | final | 55.180 | 51.736 | 58.056 | 60.528 | 1.008 | 0.853..1.088 | noise | 11 | 147456 |
| records | `view_and_project` | base2 | 55.403 | 52.889 | 56.875 | 57.958 | 1.012 | 0.908..1.064 | noise | 11 | 147456 |
| records | `serialize` | base | 102.444 | 98.264 | 117.945 | 110.097 |  |  |  | 8 | 98567 |
| records | `serialize` | final | 104.444 | 99.167 | 111.403 | 111.292 | 1.020 | 0.887..1.111 | noise | 8 | 98567 |
| records | `serialize` | base2 | 102.319 | 93.639 | 106.236 | 107.931 | 0.999 | 0.830..1.054 | noise | 8 | 98567 |
| records | `serializer_64` | base | 106.222 | 102.500 | 120.708 | 114.222 |  |  |  | 3 | 73 |
| records | `serializer_64` | final | 108.319 | 104.695 | 114.236 | 114.278 | 1.020 | 0.867..1.084 | noise | 3 | 73 |
| records | `serializer_64` | base2 | 105.903 | 100.847 | 119.514 | 111.847 | 0.997 | 0.850..1.134 | noise | 3 | 73 |
| records | `codecs_decode` | base | 113.347 | 106.125 | 138.250 | 120.778 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | final | 115.097 | 109.222 | 122.028 | 122.472 | 1.015 | 0.825..1.107 | noise | 19 | 77280 |
| records | `codecs_decode` | base2 | 114.486 | 107.569 | 120.695 | 120.361 | 1.010 | 0.823..1.112 | noise | 19 | 77280 |
| records | `codecs_encode` | base | 176.153 | 168.847 | 209.333 | 183.750 |  |  |  | 6 | 41887 |
| records | `codecs_encode` | final | 179.236 | 172.570 | 182.945 | 184.917 | 1.018 | 0.824..1.053 | noise | 6 | 41887 |
| records | `codecs_encode` | base2 | 176.097 | 169.153 | 180.472 | 182.542 | 1.000 | 0.834..1.039 | noise | 6 | 41887 |
