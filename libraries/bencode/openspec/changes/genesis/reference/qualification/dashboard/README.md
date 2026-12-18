# Offline benchmark page

Run the commands from this directory. The page is a single HTML file
containing the [native](../views/summary.csv) and [browser](../web/web-summary.csv)
summaries. It loads no code or data from the network.

```sh
python3 -B ../views/measurements.py check
python3 -B ../web/driver/report.py
python3 -B chart.py /tmp/bencode-benchmarks.html
python3 -B verify.py /tmp/bencode-benchmarks.html
```

Generation uses Python 3.10 or newer. The optional page check uses Python
Playwright with a Chromium executable. Set `CHROMIUM` to select it.
The check exercises both suites, numeric labels, filtering, CSV downloads
and narrow layouts. It checks the recorded data without rerunning timings.
