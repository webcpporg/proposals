# Status

Accepted on 2026-12-16 with the organization's change `cxx23`, whose `reference/STATUS.md` holds
what was built and run for the whole collection. For this library alone, from the superproject's
root, on the branch `cxx23` of both:

```sh
b2 -a libs/document/test libs/document/example
python3 tools/doc/doc-check.py --library document
```
