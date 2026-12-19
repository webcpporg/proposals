#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build an offline, searchable tour from the actual public include tree."""

import argparse
import html
from importlib import import_module
from pathlib import Path
import re

# Pygments is installed only where the tour is built, so it is imported by name, as the
# superproject's optional plotting modules are.
highlight = import_module('pygments').highlight
HtmlFormatter = import_module('pygments.formatters').HtmlFormatter
CppLexer = import_module('pygments.lexers').CppLexer


# Each entry gives one responsibility and a concrete condition to check in the code.
CHAPTERS = {
    'Foundations': [
        ('config.hpp', 'Exception policy',
         'Read WebCPP Config first. The local opt-out survives inclusion. Both global and '
         'compiler-level opt-outs disable throwing accessors.'),
        ('types.hpp', 'Kinds and byte ranges',
         'Follow the four kinds, read-only byte spans, mutable output buffers and integral '
         'target constraints. Stable ranges reject temporary owning buffers. Keys compare '
         'by unsigned octet.'),
        ('options.hpp', 'Budgets and framing',
         'See how a whole document differs from a prefix. The digit limit excludes the '
         'minus sign. Only explicit inspection accepts redundant length digits.'),
        ('error.hpp', 'Bencode error codes',
         'The Boost.System category separates malformed integers from conversion overflow. '
         'It also distinguishes incomplete values, key order, duplicate keys and workspace '
         'exhaustion.'),
        ('diagnostic.hpp', 'Located failures',
         'Read the absolute offset separately from bytes consumed on this call. The '
         'optional downstream cause carries a handler error. The result alias uses '
         'Boost.System.'),
    ],
    'Reading': [
        ('events.hpp', 'Structural observations',
         'Every event lends at most one fragment. Counts, payload boundaries and offsets '
         'allow consumers to locate wire bytes. A parser workspace contains nesting frames.'),
        ('detail/reader.hpp', 'One grammar',
         'Start at consume and follow the state transitions. The byte-string payload step '
         'advances by the available count. Stable readers borrow earlier keys for ordering, '
         'while structural events preserve the input order.'),
        ('detail/integer_projection.hpp', 'Machine integers and exact fragments',
         'The final slice is read in place for a contiguous integer. A 20-byte scratch area '
         'supports fragmented 64-bit conversions. Larger values take the decimal callback '
         'path.'),
        ('basic_parser.hpp', 'Incremental callbacks',
         'write_some reports consumption from the current buffer. The more flag '
         'distinguishes an open input stream from EOF. On failure, further writes consume '
         'nothing until reset.'),
        ('validate.hpp', 'Stable input and strict validation',
         'Use read_all for synchronous events over a stable buffer. validate_canonical '
         'discards events and checks a complete frame. The overload without workspace uses '
         '64 local nesting frames.'),
    ],
    'Borrowed values': [
        ('views/value.hpp', 'Typed access and iterators',
         'An indexed node exposes its kind, original spelling and payload. Only get_integer '
         'requires an integer precondition. try_to_number checks the kind and range itself.'),
        ('views/container.hpp', 'Range traversal',
         'children skips complete subtrees, descendants walks them in preorder and entries '
         'projects object pairs. Copy a returned string or span only when the backing bytes '
         'cannot stay alive.'),
        ('views/index.hpp', 'Index ownership',
         'The document owns or borrows the index and always borrows the input. Read the PMR '
         'growth bound, compact record selection and fixed storage paths. Moving the owner '
         'requires new handles.'),
        ('views.hpp', 'Top-level field selection',
         'find_view locates the exact encoded field in a strict document without a full '
         'token table. It still checks the suffix. Use encoded_bytes for torrent identity.'),
    ],
    'Writing': [
        ('sink.hpp', 'Output destinations',
         'A sink accepts a whole segment or reports a failure. span_sink checks capacity '
         'before copying. count_sink counts without touching byte bodies.'),
        ('detail/write_packet.hpp', 'Partial tokens',
         'The packet tracks a prefix, borrowed body and possible integer terminator. The '
         'serializer can resume even in a length prefix. The first failure is retained.'),
        ('encoder.hpp', 'Canonical event output',
         'Follow the array and object transitions, checked key ordering, decimal validation '
         'and resource budgets. Reset discards the traversal and retains the bound sink.'),
        ('serializer.hpp', 'Pull-based output',
         'reset binds a stable source and creates its cursor. read returns a view into the '
         'caller buffer. Boost.Compat stores the move-only traversal so the same path works '
         'on WebAssembly.'),
    ],
    'Application data': [
        ('adapters/record.hpp', 'Shared field ordering',
         'Boost.Describe supplies members. Boost.Mp11 sorts their effective names after '
         'field_name overrides. The schema checks nested records, sequences and maps. '
         'Boost.Variant2 stores the active field state.'),
        ('adapters/parse_into.hpp', 'Direct record construction',
         'parser_for binds the typed consumer to basic_parser. parse_into rejects trailing '
         'bytes. A sequence or map may retain completed entries after a later '
         'error.'),
        ('adapters/project.hpp', 'Project an existing subtree',
         'Project a canonical subtree into a typed destination. Check described keys, '
         'insert dynamic entries and range-check integers without reparsing.'),
        ('adapters/emit.hpp', 'Application cursor',
         'A small state machine submits a single encoder operation at a time. Sequence '
         'order follows iteration. Maps use sorted entry pointers. Root cursors support '
         'argument-dependent lookup.'),
        ('adapters.hpp', 'Complete serialization',
         'The free serialize operation drains the incremental writer. On a reported error '
         'the partial result is discarded. This header also brings the typed input and '
         'projection entry points together.'),
        ('codecs.hpp', 'Optional WebCPP Codecs',
         'The value_codec extension measures a repeatable source with the counting sink, '
         'then writes the final span. Decoding keeps partial records private. Include this '
         'file explicitly.'),
        ('bencode.hpp', 'Library entry point',
         'The umbrella assembles the default Bencode API. The optional Codecs adapter has '
         'its own header and B2 target. Applications needing only a parser can include '
         'basic_parser.hpp directly.'),
    ]
}

STYLE = """
*{box-sizing:border-box}
body{margin:0;background:#fafaf8;color:#102f3a;font:16px/1.52 system-ui,sans-serif}
header{background:#102f3a;
color:#f2faf6;
padding:24px 4%;
border-top:5px solid #24b999;
display:flex;
align-items:center;
justify-content:space-between;
gap:16px}
header h1{font-size:clamp(23px,2.4vw,34px);letter-spacing:-.04em;margin:4px 0 0}
header span,.lead,nav h3{font-size:12px;
letter-spacing:.12em;
font-weight:700;
text-transform:uppercase}
header span{color:#79dbc3}header div:last-child{font-size:14px;color:#deeeea}
main{max-width:1660px;margin:auto;display:grid;grid-template-columns:292px minmax(0,1fr)}
aside{position:sticky;
top:0;
height:100vh;
overflow-y:auto;
padding:18px 13px 30px 17px;
border-right:1px solid #dae3df;
background:#f0f4f1}
input{width:100%;border:1px solid #bbc9c2;border-radius:5px;padding:10px;font-size:15px}
nav h3{margin:20px 0 5px;color:#375865;padding-left:7px}
nav a{display:block;
color:inherit;
text-decoration:none;
font:14px/1.5 ui-monospace,monospace;
padding:6px;
border-left:3px solid transparent;
overflow-wrap:anywhere}
a[hidden],section[hidden]{display:none}
nav a:hover,nav a.active{background:#d1eee6;
border-color:#00846a;
color:#005948}
nav small{font-size:11px;margin-right:8px;color:#56727b}
article{padding:30px clamp(14px,3.4vw,48px);min-width:0}
.lead{color:#006b59}
h2{margin:5px 0 12px;letter-spacing:-.025em;font-size:clamp(23px,2vw,31px);overflow-wrap:anywhere}
p{max-width:83ch;margin:6px 0 18px}
.deps a{color:#005d57;
display:inline-block;
margin:3px 8px 3px 0;
padding:3px 6px;
background:#e7f1ee;
font:13px/1.5 monospace;
text-decoration:none;
border-radius:3px}
.deps{font-size:14px;margin-bottom:16px}
.tools{display:flex;
gap:12px;
align-items:center;
justify-content:space-between;
flex-wrap:wrap;
background:#193c49;
padding:11px 16px;
border-radius:7px 7px 0 0;
color:#e5f2f1;
font:13px/1.5 monospace;
overflow-wrap:anywhere}
button,.tools a{border:1px solid #afcdca;
color:inherit;
font:inherit;
border-radius:4px;
background:transparent;
padding:5px 9px;
text-decoration:none;
cursor:pointer}
pre{margin:0;
overflow:auto;
background:white;
border:1px solid #d6e3e0;
padding:14px;
font:14px/1.6 ui-monospace,'Liberation Mono',monospace;
tab-size:4}
pre.wrap{white-space:pre-wrap;overflow-wrap:anywhere}
footer{padding-top:16px;display:flex;justify-content:space-between;gap:16px;flex-wrap:wrap}
footer a{color:#006752;text-decoration:none;font:14px/1.6 monospace}
@media(max-width:760px){header{display:block}
main{display:block}
aside{position:static;
height:auto;
max-height:32vh;
padding:9px 14px}
article{padding-top:20px}
nav a{font-size:13px}
.tools{padding:9px;
gap:5px}
}
@media print{aside,.tools button,.tools a,footer{display:none}
section[hidden]{display:block}
main{display:block}
section{break-before:page}
pre{white-space:pre-wrap;
font-size:9pt}
}
"""

SCRIPT = r"""
const nav = Array.from(document.querySelectorAll('nav a'));
const sections = Array.from(document.querySelectorAll('section'));
function choose(){
    const n = nav.findIndex(a => a.hash === location.hash);
    const selected = n < 0 ? 0 : n;
    sections.forEach((s,i) => s.hidden = i !== selected);
    nav.forEach((a,i) => a.classList.toggle('active', i === selected));
    const target = nav[selected], side = document.querySelector('aside');
    const r = target.getBoundingClientRect(), box = side.getBoundingClientRect();
    if(r.bottom > box.bottom || r.top < box.top) side.scrollTop += r.top - box.top - 90;
    window.scrollTo(0,0);
}
window.addEventListener('hashchange',choose);
document.querySelector('input').oninput = e => {
    const query = e.target.value.toLowerCase().trim();
    nav.forEach((a,i)=> a.hidden = !sections[i].textContent.toLowerCase().includes(query));
    document.querySelector('output').textContent =
        nav.some(a=>!a.hidden) ? '' : 'No matching headers';
};
document.querySelectorAll('button').forEach(b => b.onclick=()=>{
    const source = b.closest('section').querySelector('pre');
    const wrapped = source.classList.toggle('wrap');
    b.textContent = wrapped ? 'Unwrap' : 'Wrap lines';
});
document.querySelectorAll('a[download]').forEach(a => {
    const text = a.closest('section').querySelector('pre').textContent;
    a.href = URL.createObjectURL(new Blob([text],{type:'text/plain;charset=utf-8'}));
});
choose();
"""


def build(output):
    root = Path(__file__).resolve().parents[1] / 'include/webcpp'
    files = {p.relative_to(root).as_posix().removeprefix('bencode/'): p
             for p in root.rglob('*.hpp')}
    items = [(group, *entry) for group, entries in CHAPTERS.items() for entry in entries]
    ids = {name: f'h{i:02}' for i, (_, name, _, _) in enumerate(items, 1)}
    if len(items) != len(files) or files.keys() != ids.keys():
        raise SystemExit(f'Header inventory changed: {files.keys() ^ ids.keys()}')
    links, pages, lines = [], [], 0
    lexer = CppLexer(stripnl=False, ensurenl=False)
    formatter = HtmlFormatter(nowrap=True, style='friendly')
    for i, (group, name, title, desc) in enumerate(items):
        if not i or group != items[i-1][0]:
            links.append(f'<h3>{group}</h3>')
        key = ids[name]
        links.append(f'<a href="#{key}"><small>{i+1:02}</small>{name}</a>')
        path = files[name]
        text = path.read_text()
        code = highlight(text, lexer, formatter)
        body = html.unescape(re.sub('<[^>]*>', '', code))
        if body != text:
            raise ValueError(f'Highlighted source differs from {name}')
        count = len(text.splitlines())
        lines += count
        local = re.findall(r'^#include <webcpp/bencode/(.*?)>', text, re.M)
        deps = ''.join(f'<a href="#{ids[dep]}">{dep}</a>' for dep in local)
        heading = 'Includes ' if deps else ''
        prev = items[i-1][1] if i else None
        after = items[i+1][1] if i+1 < len(items) else None
        previous = f'<a href="#{ids[prev]}">← {prev}</a>' if prev else '<span></span>'
        following = f'<a href="#{ids[after]}">{after} →</a>' if after else ''
        pages.append(f"""<section id="{key}"><div class="lead">{i+1:02} / {group}</div>
<h2>{name}</h2><p><strong>{title}.</strong> {html.escape(desc)}</p>
<div class="deps">{heading}{deps}</div>
<div class="tools"><span>{path.relative_to(root.parent)} · {count} lines</span>
<div><button>Wrap lines</button> <a download="{path.name}">Download</a></div></div>
<pre>{code}</pre><footer>{previous}{following}</footer></section>""")
    styles = formatter.get_style_defs('pre')
    page = f'''<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>WebCPP Bencode | Header guide</title><style>{STYLE}{styles}</style>
<header><div><span>WebCPP • C++23 • Boost 1.93</span><h1>Bencode header guide</h1></div>
<div>{len(items)} headers · {lines:,} lines · BSL 1.0</div></header>
<main><aside><input aria-label="Search source and filenames"
 type="search" placeholder="Search source and filenames">
<output></output><nav>{''.join(links)}</nav></aside><article>{''.join(pages)}</article></main>
<script>{SCRIPT}</script></html>'''
    output.write_text(page, encoding='utf-8')
    print(f'Verified all {len(items)} source files, {lines} lines.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    build(parser.parse_args().output)
