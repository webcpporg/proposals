# Native Bencode comparison against baseline

Microseconds per operation. Median, minimum and maximum of the run medians; p95 over all batch averages. Ratios divide by the baseline, per round and overall. A verdict leaves noise only when every round differs by more than 3% in the same direction.

| Input | Operation | Build | Median | Min | Max | p95 | Ratio | Rounds | Verdict | New calls | Peak B |
|---|---|---|---:|---:|---:|---:|---:|---|---|---:|---:|
| small | `view` | baseline | 0.059 | 0.059 | 0.092 | 0.094 |  |  |  | 1 | 144 |
| small | `view` | unit | 0.061 | 0.059 | 0.066 | 0.067 | 1.033 | 0.716..1.068 | noise | 1 | 144 |
| small | `view` | old_project | 0.060 | 0.059 | 0.062 | 0.063 | 1.002 | 0.645..1.007 | noise | 1 | 144 |
| small | `view` | old_emit | 0.060 | 0.058 | 0.062 | 0.063 | 1.014 | 0.675..1.054 | noise | 1 | 144 |
| small | `view_fixed` | baseline | 0.056 | 0.054 | 0.064 | 0.064 |  |  |  | 0 | 0 |
| small | `view_fixed` | unit | 0.055 | 0.054 | 0.057 | 0.058 | 0.988 | 0.872..1.038 | noise | 0 | 0 |
| small | `view_fixed` | old_project | 0.054 | 0.054 | 0.057 | 0.058 | 0.978 | 0.857..1.035 | noise | 0 | 0 |
| small | `view_fixed` | old_emit | 0.055 | 0.054 | 0.057 | 0.057 | 0.990 | 0.892..1.028 | noise | 0 | 0 |
| small | `find_view` | baseline | 0.035 | 0.033 | 0.040 | 0.040 |  |  |  | 0 | 0 |
| small | `find_view` | unit | 0.035 | 0.034 | 0.043 | 0.043 | 1.012 | 0.884..1.243 | noise | 0 | 0 |
| small | `find_view` | old_project | 0.034 | 0.034 | 0.035 | 0.035 | 0.980 | 0.853..1.034 | noise | 0 | 0 |
| small | `find_view` | old_emit | 0.035 | 0.034 | 0.036 | 0.036 | 1.004 | 0.905..1.059 | noise | 0 | 0 |
| small | `view_and_find` | baseline | 0.068 | 0.067 | 0.108 | 0.108 |  |  |  | 1 | 144 |
| small | `view_and_find` | unit | 0.070 | 0.068 | 0.073 | 0.074 | 1.039 | 0.681..1.070 | noise | 1 | 144 |
| small | `view_and_find` | old_project | 0.068 | 0.068 | 0.071 | 0.071 | 1.006 | 0.631..1.027 | noise | 1 | 144 |
| small | `view_and_find` | old_emit | 0.070 | 0.067 | 0.074 | 0.074 | 1.029 | 0.665..1.106 | noise | 1 | 144 |
| small | `events` | baseline | 0.098 | 0.097 | 0.106 | 0.108 |  |  |  | 1 | 48 |
| small | `events` | unit | 0.098 | 0.092 | 0.106 | 0.106 | 0.996 | 0.926..1.033 | noise | 1 | 48 |
| small | `events` | old_project | 0.097 | 0.091 | 0.102 | 0.102 | 0.986 | 0.864..1.034 | noise | 1 | 48 |
| small | `events` | old_emit | 0.099 | 0.095 | 0.101 | 0.105 | 1.003 | 0.947..1.040 | noise | 1 | 48 |
| small | `events_64` | baseline | 0.098 | 0.092 | 0.105 | 0.105 |  |  |  | 1 | 48 |
| small | `events_64` | unit | 0.097 | 0.091 | 0.100 | 0.100 | 0.990 | 0.914..1.074 | noise | 1 | 48 |
| small | `events_64` | old_project | 0.094 | 0.090 | 0.102 | 0.102 | 0.960 | 0.858..1.040 | noise | 1 | 48 |
| small | `events_64` | old_emit | 0.096 | 0.094 | 0.100 | 0.101 | 0.976 | 0.950..1.035 | noise | 1 | 48 |
| small | `parse_into` | baseline | 0.133 | 0.127 | 0.150 | 0.151 |  |  |  | 1 | 48 |
| small | `parse_into` | unit | 0.135 | 0.132 | 0.140 | 0.142 | 1.021 | 0.902..1.053 | noise | 1 | 48 |
| small | `parse_into` | old_project | 0.133 | 0.132 | 0.136 | 0.137 | 1.006 | 0.903..1.047 | noise | 1 | 48 |
| small | `parse_into` | old_emit | 0.138 | 0.128 | 0.145 | 0.147 | 1.042 | 0.963..1.049 | noise | 1 | 48 |
| small | `parser_for_64` | baseline | 0.126 | 0.123 | 0.144 | 0.197 |  |  |  | 1 | 48 |
| small | `parser_for_64` | unit | 0.127 | 0.124 | 0.133 | 0.134 | 1.013 | 0.919..1.014 | noise | 1 | 48 |
| small | `parser_for_64` | old_project | 0.125 | 0.121 | 0.133 | 0.134 | 0.998 | 0.900..1.004 | noise | 1 | 48 |
| small | `parser_for_64` | old_emit | 0.124 | 0.122 | 0.129 | 0.132 | 0.989 | 0.882..1.008 | noise | 1 | 48 |
| small | `project_only` | baseline | 0.015 | 0.015 | 0.016 | 0.017 |  |  |  | 0 | 0 |
| small | `project_only` | unit | 0.018 | 0.018 | 0.019 | 0.019 | 1.144 | 1.068..1.210 | slower | 0 | 0 |
| small | `project_only` | old_project | 0.016 | 0.015 | 0.016 | 0.016 | 1.009 | 0.966..1.048 | noise | 0 | 0 |
| small | `project_only` | old_emit | 0.018 | 0.018 | 0.019 | 0.019 | 1.162 | 1.122..1.217 | slower | 0 | 0 |
| small | `view_and_project` | baseline | 0.070 | 0.070 | 0.108 | 0.109 |  |  |  | 1 | 144 |
| small | `view_and_project` | unit | 0.077 | 0.073 | 0.079 | 0.146 | 1.099 | 0.717..1.123 | noise | 1 | 144 |
| small | `view_and_project` | old_project | 0.072 | 0.071 | 0.077 | 0.079 | 1.030 | 0.672..1.099 | noise | 1 | 144 |
| small | `view_and_project` | old_emit | 0.079 | 0.072 | 0.085 | 0.085 | 1.124 | 0.687..1.206 | noise | 1 | 144 |
| small | `serialize` | baseline | 0.180 | 0.174 | 0.212 | 0.213 |  |  |  | 4 | 55 |
| small | `serialize` | unit | 0.188 | 0.182 | 0.194 | 0.203 | 1.043 | 0.904..1.051 | noise heap | 4 | 57 |
| small | `serialize` | old_project | 0.187 | 0.182 | 0.193 | 0.196 | 1.037 | 0.882..1.097 | noise heap | 4 | 57 |
| small | `serialize` | old_emit | 0.182 | 0.179 | 0.196 | 0.201 | 1.010 | 0.909..1.114 | noise | 4 | 55 |
| small | `serializer_64` | baseline | 0.171 | 0.157 | 0.211 | 0.211 |  |  |  | 3 | 41 |
| small | `serializer_64` | unit | 0.168 | 0.162 | 0.173 | 0.186 | 0.985 | 0.786..1.099 | noise heap | 3 | 57 |
| small | `serializer_64` | old_project | 0.169 | 0.156 | 0.200 | 0.230 | 0.989 | 0.808..1.111 | noise heap | 3 | 57 |
| small | `serializer_64` | old_emit | 0.162 | 0.159 | 0.169 | 0.170 | 0.947 | 0.767..1.060 | noise | 3 | 41 |
| small | `codecs_decode` | baseline | 0.136 | 0.125 | 0.141 | 0.204 |  |  |  | 1 | 48 |
| small | `codecs_decode` | unit | 0.140 | 0.127 | 0.148 | 0.150 | 1.030 | 0.954..1.094 | noise | 1 | 48 |
| small | `codecs_decode` | old_project | 0.137 | 0.126 | 0.154 | 0.158 | 1.005 | 0.968..1.098 | noise | 1 | 48 |
| small | `codecs_decode` | old_emit | 0.136 | 0.127 | 0.138 | 0.139 | 1.002 | 0.958..1.091 | noise | 1 | 48 |
| small | `codecs_encode` | baseline | 0.296 | 0.274 | 0.376 | 0.383 |  |  |  | 6 | 65 |
| small | `codecs_encode` | unit | 0.303 | 0.293 | 0.308 | 0.315 | 1.023 | 0.791..1.108 | noise heap | 6 | 81 |
| small | `codecs_encode` | old_project | 0.298 | 0.282 | 0.409 | 0.414 | 1.007 | 0.794..1.273 | noise heap | 6 | 81 |
| small | `codecs_encode` | old_emit | 0.286 | 0.271 | 0.300 | 0.300 | 0.965 | 0.761..1.067 | noise | 6 | 65 |
| binary | `view` | baseline | 0.073 | 0.062 | 0.083 | 0.094 |  |  |  | 1 | 192 |
| binary | `view` | unit | 0.073 | 0.062 | 0.073 | 0.094 | 0.997 | 0.751..1.164 | noise | 1 | 192 |
| binary | `view` | old_project | 0.062 | 0.062 | 0.073 | 0.094 | 0.856 | 0.751..1.164 | noise | 1 | 192 |
| binary | `view` | old_emit | 0.062 | 0.062 | 0.073 | 0.083 | 0.856 | 0.751..1.168 | noise | 1 | 192 |
| binary | `view_fixed` | baseline | 0.062 | 0.062 | 0.073 | 0.084 |  |  |  | 0 | 0 |
| binary | `view_fixed` | unit | 0.062 | 0.062 | 0.073 | 0.073 | 1.000 | 0.856..1.164 | noise | 0 | 0 |
| binary | `view_fixed` | old_project | 0.062 | 0.062 | 0.073 | 0.073 | 1.000 | 0.856..1.000 | noise | 0 | 0 |
| binary | `view_fixed` | old_emit | 0.062 | 0.062 | 0.062 | 0.073 | 1.000 | 0.856..1.000 | noise | 0 | 0 |
| binary | `find_view` | baseline | 0.042 | 0.042 | 0.042 | 0.052 |  |  |  | 0 | 0 |
| binary | `find_view` | unit | 0.042 | 0.042 | 0.052 | 0.052 | 1.000 | 0.994..1.246 | noise | 0 | 0 |
| binary | `find_view` | old_project | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `find_view` | old_emit | 0.042 | 0.042 | 0.042 | 0.052 | 1.000 | 1.000..1.000 | noise | 0 | 0 |
| binary | `view_and_find` | baseline | 0.094 | 0.073 | 0.094 | 0.104 |  |  |  | 1 | 192 |
| binary | `view_and_find` | unit | 0.083 | 0.073 | 0.084 | 0.104 | 0.888 | 0.888..1.140 | noise | 1 | 192 |
| binary | `view_and_find` | old_project | 0.083 | 0.073 | 0.083 | 0.094 | 0.888 | 0.779..1.140 | noise | 1 | 192 |
| binary | `view_and_find` | old_emit | 0.083 | 0.073 | 0.083 | 0.094 | 0.888 | 0.779..1.140 | noise | 1 | 192 |
| binary | `events` | baseline | 0.125 | 0.115 | 0.146 | 0.146 |  |  |  | 1 | 48 |
| binary | `events` | unit | 0.125 | 0.115 | 0.125 | 0.125 | 1.000 | 0.858..1.089 | noise | 1 | 48 |
| binary | `events` | old_project | 0.115 | 0.115 | 0.125 | 0.135 | 0.918 | 0.858..1.092 | noise | 1 | 48 |
| binary | `events` | old_emit | 0.115 | 0.115 | 0.125 | 0.125 | 0.918 | 0.858..1.002 | noise | 1 | 48 |
| binary | `events_64` | baseline | 23.125 | 22.979 | 27.125 | 34.156 |  |  |  | 1 | 48 |
| binary | `events_64` | unit | 24.104 | 22.416 | 25.188 | 25.281 | 1.042 | 0.929..1.066 | noise | 1 | 48 |
| binary | `events_64` | old_project | 23.177 | 22.000 | 24.114 | 24.188 | 1.002 | 0.871..1.040 | noise | 1 | 48 |
| binary | `events_64` | old_emit | 22.969 | 21.958 | 24.094 | 24.354 | 0.993 | 0.888..1.000 | noise | 1 | 48 |
| binary | `parse_into` | baseline | 3.312 | 3.229 | 3.844 | 4.396 |  |  |  | 2 | 262192 |
| binary | `parse_into` | unit | 3.438 | 3.292 | 3.583 | 3.615 | 1.038 | 0.932..1.065 | noise | 2 | 262192 |
| binary | `parse_into` | old_project | 3.281 | 3.188 | 3.479 | 3.604 | 0.991 | 0.905..1.010 | noise | 2 | 262192 |
| binary | `parse_into` | old_emit | 3.292 | 3.250 | 3.427 | 3.438 | 0.994 | 0.892..1.023 | noise | 2 | 262192 |
| binary | `parser_for_64` | baseline | 46.312 | 43.761 | 53.688 | 55.250 |  |  |  | 15 | 589872 |
| binary | `parser_for_64` | unit | 45.312 | 43.386 | 51.000 | 52.646 | 0.978 | 0.872..1.035 | noise | 15 | 589872 |
| binary | `parser_for_64` | old_project | 44.021 | 43.490 | 45.594 | 45.875 | 0.951 | 0.829..1.003 | noise | 15 | 589872 |
| binary | `parser_for_64` | old_emit | 43.886 | 42.864 | 46.812 | 49.635 | 0.948 | 0.839..1.011 | noise | 15 | 589872 |
| binary | `project_only` | baseline | 3.292 | 3.042 | 3.375 | 3.375 |  |  |  | 1 | 262144 |
| binary | `project_only` | unit | 3.146 | 3.073 | 3.344 | 3.375 | 0.956 | 0.938..1.072 | noise | 1 | 262144 |
| binary | `project_only` | old_project | 3.104 | 3.021 | 3.375 | 3.396 | 0.943 | 0.901..1.025 | noise | 1 | 262144 |
| binary | `project_only` | old_emit | 3.094 | 3.042 | 3.635 | 3.646 | 0.940 | 0.930..1.097 | noise | 1 | 262144 |
| binary | `view_and_project` | baseline | 3.208 | 3.146 | 3.448 | 3.448 |  |  |  | 2 | 262336 |
| binary | `view_and_project` | unit | 3.271 | 3.125 | 3.490 | 3.510 | 1.019 | 0.955..1.033 | noise | 2 | 262336 |
| binary | `view_and_project` | old_project | 3.156 | 3.104 | 3.240 | 3.271 | 0.984 | 0.900..1.003 | noise | 2 | 262336 |
| binary | `view_and_project` | old_emit | 3.135 | 3.115 | 3.292 | 3.312 | 0.977 | 0.923..0.997 | noise | 2 | 262336 |
| binary | `serialize` | baseline | 12.271 | 11.625 | 15.479 | 15.521 |  |  |  | 10 | 394023 |
| binary | `serialize` | unit | 12.229 | 11.719 | 15.135 | 15.167 | 0.997 | 0.821..1.069 | noise heap | 10 | 394039 |
| binary | `serialize` | old_project | 11.604 | 11.521 | 13.729 | 13.854 | 0.946 | 0.887..1.005 | noise heap | 10 | 394039 |
| binary | `serialize` | old_emit | 11.875 | 11.646 | 12.521 | 12.844 | 0.968 | 0.777..1.004 | noise | 10 | 394023 |
| binary | `serializer_64` | baseline | 18.438 | 17.552 | 20.239 | 20.812 |  |  |  | 3 | 41 |
| binary | `serializer_64` | unit | 18.896 | 18.364 | 20.823 | 20.833 | 1.025 | 0.952..1.102 | noise heap | 3 | 57 |
| binary | `serializer_64` | old_project | 18.333 | 17.584 | 18.469 | 19.271 | 0.994 | 0.889..1.006 | noise heap | 3 | 57 |
| binary | `serializer_64` | old_emit | 18.386 | 17.542 | 19.260 | 20.584 | 0.997 | 0.910..1.097 | noise | 3 | 41 |
| binary | `codecs_decode` | baseline | 3.354 | 3.198 | 3.792 | 5.000 |  |  |  | 2 | 262192 |
| binary | `codecs_decode` | unit | 3.302 | 3.229 | 3.521 | 3.521 | 0.984 | 0.890..1.028 | noise | 2 | 262192 |
| binary | `codecs_decode` | old_project | 3.229 | 3.198 | 3.302 | 3.323 | 0.963 | 0.854..1.003 | noise | 2 | 262192 |
| binary | `codecs_decode` | old_emit | 3.198 | 3.198 | 3.448 | 3.490 | 0.953 | 0.843..1.028 | noise | 2 | 262192 |
| binary | `codecs_encode` | baseline | 4.511 | 4.312 | 4.812 | 4.823 |  |  |  | 6 | 262215 |
| binary | `codecs_encode` | unit | 4.511 | 4.375 | 4.761 | 4.781 | 1.000 | 0.958..1.053 | noise heap | 6 | 262231 |
| binary | `codecs_encode` | old_project | 4.375 | 4.333 | 4.458 | 4.479 | 0.970 | 0.913..1.012 | noise heap | 6 | 262231 |
| binary | `codecs_encode` | old_emit | 4.427 | 4.271 | 4.875 | 4.875 | 0.981 | 0.942..1.013 | noise | 6 | 262215 |
| records | `view` | baseline | 35.847 | 34.778 | 38.222 | 42.222 |  |  |  | 10 | 147456 |
| records | `view` | unit | 35.028 | 34.028 | 36.875 | 37.542 | 0.977 | 0.937..1.027 | noise | 10 | 147456 |
| records | `view` | old_project | 34.639 | 33.889 | 35.611 | 36.931 | 0.966 | 0.926..0.982 | noise | 10 | 147456 |
| records | `view` | old_emit | 34.333 | 34.014 | 39.431 | 46.958 | 0.958 | 0.923..1.054 | noise | 10 | 147456 |
| records | `view_fixed` | baseline | 42.750 | 40.778 | 53.917 | 57.000 |  |  |  | 0 | 0 |
| records | `view_fixed` | unit | 43.194 | 41.028 | 52.305 | 58.833 | 1.010 | 0.817..1.174 | noise | 0 | 0 |
| records | `view_fixed` | old_project | 41.680 | 40.570 | 46.708 | 60.153 | 0.975 | 0.866..1.001 | noise | 0 | 0 |
| records | `view_fixed` | old_emit | 41.903 | 40.889 | 44.708 | 44.958 | 0.980 | 0.777..1.003 | noise | 0 | 0 |
| records | `events` | baseline | 69.194 | 68.042 | 82.903 | 84.653 |  |  |  | 2 | 144 |
| records | `events` | unit | 67.333 | 62.611 | 73.444 | 73.778 | 0.973 | 0.833..1.067 | noise | 2 | 144 |
| records | `events` | old_project | 66.069 | 64.292 | 69.403 | 70.097 | 0.955 | 0.837..1.004 | noise | 2 | 144 |
| records | `events` | old_emit | 67.097 | 64.805 | 73.430 | 73.556 | 0.970 | 0.796..1.031 | noise | 2 | 144 |
| records | `events_64` | baseline | 76.028 | 73.972 | 80.514 | 81.278 |  |  |  | 2 | 144 |
| records | `events_64` | unit | 75.958 | 68.319 | 78.097 | 78.292 | 0.999 | 0.901..1.045 | noise | 2 | 144 |
| records | `events_64` | old_project | 71.903 | 69.125 | 74.944 | 75.778 | 0.946 | 0.905..0.990 | noise | 2 | 144 |
| records | `events_64` | old_emit | 71.597 | 68.500 | 79.417 | 79.444 | 0.942 | 0.851..1.007 | noise | 2 | 144 |
| records | `parse_into` | baseline | 112.111 | 110.028 | 129.389 | 132.889 |  |  |  | 19 | 77280 |
| records | `parse_into` | unit | 118.014 | 108.861 | 131.778 | 133.320 | 1.053 | 0.981..1.093 | noise | 19 | 77280 |
| records | `parse_into` | old_project | 112.486 | 107.569 | 117.750 | 118.681 | 1.003 | 0.910..1.020 | noise | 19 | 77280 |
| records | `parse_into` | old_emit | 113.736 | 109.097 | 117.542 | 118.139 | 1.014 | 0.868..1.048 | noise | 19 | 77280 |
| records | `parser_for_64` | baseline | 127.222 | 122.014 | 147.972 | 153.375 |  |  |  | 19 | 77280 |
| records | `parser_for_64` | unit | 128.583 | 123.250 | 134.611 | 151.889 | 1.011 | 0.910..1.024 | noise | 19 | 77280 |
| records | `parser_for_64` | old_project | 123.639 | 121.278 | 128.403 | 133.472 | 0.972 | 0.868..1.018 | noise | 19 | 77280 |
| records | `parser_for_64` | old_emit | 129.097 | 122.847 | 131.042 | 132.750 | 1.015 | 0.873..1.030 | noise | 19 | 77280 |
| records | `project_only` | baseline | 15.542 | 13.889 | 18.000 | 18.139 |  |  |  | 1 | 32768 |
| records | `project_only` | unit | 18.542 | 17.694 | 21.153 | 25.875 | 1.193 | 1.030..1.479 | slower | 1 | 32768 |
| records | `project_only` | old_project | 15.125 | 13.917 | 16.528 | 16.556 | 0.973 | 0.917..1.087 | noise | 1 | 32768 |
| records | `project_only` | old_emit | 18.181 | 17.695 | 19.611 | 19.930 | 1.170 | 0.995..1.299 | noise | 1 | 32768 |
| records | `view_and_project` | baseline | 50.972 | 48.278 | 58.500 | 58.736 |  |  |  | 11 | 147456 |
| records | `view_and_project` | unit | 54.681 | 52.014 | 75.847 | 78.903 | 1.073 | 0.957..1.537 | noise | 11 | 147456 |
| records | `view_and_project` | old_project | 50.181 | 49.042 | 51.667 | 52.333 | 0.984 | 0.872..1.034 | noise | 11 | 147456 |
| records | `view_and_project` | old_emit | 54.278 | 52.889 | 59.333 | 61.305 | 1.065 | 0.948..1.164 | noise | 11 | 147456 |
| records | `serialize` | baseline | 93.292 | 88.597 | 106.667 | 106.944 |  |  |  | 8 | 98551 |
| records | `serialize` | unit | 101.958 | 97.778 | 109.806 | 110.500 | 1.093 | 0.955..1.183 | noise heap | 8 | 98567 |
| records | `serialize` | old_project | 103.125 | 99.555 | 107.694 | 109.069 | 1.105 | 1.010..1.144 | noise heap | 8 | 98567 |
| records | `serialize` | old_emit | 96.333 | 92.014 | 102.972 | 106.778 | 1.033 | 0.923..1.062 | noise | 8 | 98551 |
| records | `serializer_64` | baseline | 98.472 | 94.389 | 120.542 | 120.764 |  |  |  | 3 | 57 |
| records | `serializer_64` | unit | 111.097 | 105.667 | 113.167 | 116.292 | 1.128 | 0.939..1.166 | noise heap | 3 | 73 |
| records | `serializer_64` | old_project | 107.583 | 104.445 | 112.333 | 113.528 | 1.093 | 0.932..1.129 | noise heap | 3 | 73 |
| records | `serializer_64` | old_emit | 98.764 | 94.778 | 104.903 | 110.736 | 1.003 | 0.833..1.044 | noise | 3 | 57 |
| records | `codecs_decode` | baseline | 113.875 | 107.917 | 128.111 | 128.431 |  |  |  | 19 | 77280 |
| records | `codecs_decode` | unit | 115.931 | 108.945 | 121.583 | 122.792 | 1.018 | 0.896..1.068 | noise | 19 | 77280 |
| records | `codecs_decode` | old_project | 110.917 | 106.542 | 121.264 | 121.944 | 0.974 | 0.936..1.047 | noise | 19 | 77280 |
| records | `codecs_decode` | old_emit | 112.236 | 107.903 | 120.764 | 121.597 | 0.986 | 0.935..1.049 | noise | 19 | 77280 |
| records | `codecs_encode` | baseline | 154.153 | 146.000 | 176.417 | 187.917 |  |  |  | 6 | 41871 |
| records | `codecs_encode` | unit | 182.528 | 170.264 | 186.180 | 189.250 | 1.184 | 1.035..1.219 | slower heap | 6 | 41887 |
| records | `codecs_encode` | old_project | 175.305 | 171.597 | 182.708 | 183.570 | 1.137 | 1.036..1.196 | slower heap | 6 | 41887 |
| records | `codecs_encode` | old_emit | 154.195 | 146.083 | 159.389 | 166.306 | 1.000 | 0.903..1.001 | noise | 6 | 41871 |
| small | `cursor` | unit | 0.112 | 0.109 | 0.117 | 0.119 |  |  | new | 0 | 0 |
| small | `cursor` | old_project | 0.109 | 0.106 | 0.112 | 0.113 |  |  | new | 0 | 0 |
| small | `cursor` | old_emit | 0.110 | 0.105 | 0.117 | 0.117 |  |  | new | 0 | 0 |
| small | `cursor_typed` | unit | 0.172 | 0.168 | 0.193 | 0.221 |  |  | new | 0 | 0 |
| small | `cursor_typed` | old_project | 0.167 | 0.162 | 0.181 | 0.182 |  |  | new | 0 | 0 |
| small | `cursor_typed` | old_emit | 0.170 | 0.167 | 0.174 | 0.176 |  |  | new | 0 | 0 |
| binary | `cursor` | unit | 0.135 | 0.125 | 0.136 | 0.156 |  |  | new | 0 | 0 |
| binary | `cursor` | old_project | 0.125 | 0.125 | 0.135 | 0.136 |  |  | new | 0 | 0 |
| binary | `cursor` | old_emit | 0.125 | 0.125 | 0.135 | 0.136 |  |  | new | 0 | 0 |
| binary | `cursor_typed` | unit | 3.385 | 3.229 | 3.573 | 3.604 |  |  | new | 1 | 262144 |
| binary | `cursor_typed` | old_project | 3.250 | 3.240 | 3.458 | 3.542 |  |  | new | 1 | 262144 |
| binary | `cursor_typed` | old_emit | 3.271 | 3.229 | 3.417 | 3.438 |  |  | new | 1 | 262144 |
| records | `cursor` | unit | 95.417 | 89.139 | 102.611 | 105.514 |  |  | new | 0 | 0 |
| records | `cursor` | old_project | 91.903 | 87.097 | 96.458 | 101.278 |  |  | new | 0 | 0 |
| records | `cursor` | old_emit | 92.653 | 88.958 | 97.444 | 97.639 |  |  | new | 0 | 0 |
| records | `cursor_typed` | unit | 159.375 | 150.125 | 167.083 | 180.208 |  |  | new | 17 | 77184 |
| records | `cursor_typed` | old_project | 155.917 | 149.069 | 159.750 | 162.042 |  |  | new | 17 | 77184 |
| records | `cursor_typed` | old_emit | 160.750 | 153.472 | 166.611 | 169.167 |  |  | new | 17 | 77184 |
