# CBOR Wire mapping status

The [standalone mapping](https://github.com/webcpporg/cbor/tree/wire/mapping)
at 699f805 is the starting implementation. The
[editable replay](https://github.com/webcpporg/cbor/tree/wire/mapping-on-editable)
at 3a11116 belongs to the separate editable value review. These revisions predate
the unified namespace and direct Codecs decoding. The reported incomplete-type
failure in dom_wire_test remains with the editable DOM stream.

This proposal is based on proposals main 6500d67b084a591eca2993d9b8b578023f7c5e02.
The unified library belongs to [data_formats](https://github.com/webcpporg/data_formats).
The migration must be qualified at the new revisions before release.
