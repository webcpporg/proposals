# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build an experimental third peer method only inside the scratch tree."""

import os
from pathlib import Path

src = Path(os.environ["LT"])
dest = Path(os.environ["S"]) / "matched"
(dest / "libtorrent").mkdir(exist_ok=True, parents=True)
header = (src / "include/libtorrent/bdecode.hpp").read_text()
method = "bool has_soft_error(span<char> error) const;"
assert header.count(method) == 1
(dest / "libtorrent/bdecode.hpp").write_text(
    header.replace(method, method + "\n\t" + method.replace("has_soft_error", "has_aligned_error"))
)
body = (src / "src/bdecode.cpp").read_text()
start = body.index("bool bdecode_node::has_soft_error(")
end = body.index("bdecode_node::type_t bdecode_node::type()", start)
extra = body[start:end].replace("has_soft_error", "has_aligned_error")
where = extra.index("if (m_buffer[tokens[token].offset + 1] == '0'")
extra = (
    extra[:where]
    + """if (m_buffer[tokens[token].offset + 1] == '-'
                    && m_buffer[tokens[token].offset + 2] == '0')
                {
                    std::snprintf(error.data(), std::size_t(error.size()), "negative zero prefix");
                    return true;
                }
                """
    + extra[where:]
)
(dest / "bdecode.cpp").write_text(body[:end] + extra + body[end:])
