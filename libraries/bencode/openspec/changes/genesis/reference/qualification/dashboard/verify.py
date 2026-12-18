# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check an offline dashboard against both CSV files in a local Chromium build."""
import csv
import io
import os
import shutil
from pathlib import Path
import argparse
from playwright.sync_api import sync_playwright

here = Path(__file__).resolve().parent
root = here.parent
cli = argparse.ArgumentParser(description=__doc__)
cli.add_argument("page", type=Path, help="Path to the offline benchmark HTML page")
page_path = cli.parse_args().page
with (root / "web" / "web-summary.csv").open(newline="") as stream:
    web = list(csv.DictReader(stream))
with (root / "views" / "summary.csv").open(newline="") as stream:
    native = list(csv.DictReader(stream))
assert (len(web), len(native)) == (78, 840)
html = page_path
assert "@@" not in html.read_text(encoding="utf-8")


def download(page, control):
    with page.expect_download() as transfer:
        page.locator(control).click()
    return list(csv.DictReader(io.StringIO(transfer.value.path().read_text())))


def key(row):
    return row["browser"], row["operation"], row["input"], row["implementation"]


with sync_playwright() as pw:
    binary = os.environ.get("CHROMIUM", shutil.which("chromium"))
    browser = pw.chromium.launch(executable_path=binary)
    page = browser.new_page(viewport={"width": 1330, "height": 1040})
    page.set_default_timeout(15000)
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.route("**/*", lambda route: route.abort() if route.request.url.startswith(("https:", "http:")) else route.continue_())
    page.set_content(html.read_text(encoding="utf-8"))
    assert not errors, errors
    assert page.locator("#browser").is_visible() and page.locator("#native").is_hidden()
    assert page.locator("#task").input_value() == "decode"
    assert page.locator("#fixture").input_value() == "records"
    assert page.locator("#stat").input_value() == "median_us"
    selected = [r for r in web if r["input"] == "records" and r["operation"] == "decode"]
    assert sorted(download(page, "#webExport"), key=key) == sorted(selected, key=key)
    assert sorted(download(page, "#allExport"), key=key) == sorted(web, key=key)
    for width in (320, 375, 650, 768, 810, 1024, 1330):
        page.set_viewport_size({"width": width, "height": 1040})
        assert page.evaluate("document.body.scrollWidth<=innerWidth"), width
        assert page.evaluate("""[...document.querySelectorAll('#browser section')].every(el=>
            el.scrollWidth<=el.clientWidth+1)"""), width
    page.locator('#matrix [data-task="extract"][data-input="ping"]').click()
    assert "a.id" in page.locator("#webScope").inner_text()
    page.select_option("#fixture", "v2_hybrid")
    assert "info.name" in page.locator("#webScope").inner_text()
    page.select_option("#task", "decode")
    assert page.locator("#fixture").input_value() == "records"
    page.select_option("#stat", "p95_us")
    checks = page.evaluate("""rows=>{
        const number = s=>Number(s.replaceAll(',','').replaceAll('−','-').replaceAll('%',''));
        function checkDelta(text,candidate,baseline) {
            const d=100*(candidate/baseline-1);
            if(!d && text==='0%')return;
            if(Math.abs(d)<0.005 && text===(d<0?'−':'+')+'<0.01%')return;
            if(!Number.isFinite(number(text)) || Math.abs(number(text)-d)>0.00501)
                throw Error([text,d].join(' != '));
        }
        let count=0;
        for(const stat of ['median_us','p95_us']){
            q('stat').value=stat;
            const buttons=[...q('matrix').querySelectorAll('button')].map(el=>el.dataset);
            if(buttons.length!==13)throw Error('Missing task');
            for(const {task,input} of buttons){
                const button=q('matrix').querySelector('[data-task="'+task+'"][data-input="'+input+'"]');
                button.click();
                if(q('task').value!==task || q('fixture').value!==input)throw Error('Selection');
                const active=q('matrix').querySelectorAll('tbody tr.active');
                if(active.length!==1)throw Error('Missing active row');
                const src=rows.filter(r=>r.operation===task && r.input===input);
                if(src.length!==6)throw Error('Missing browser rows');
                let index=1;
                for(const browser of ['chrome','firefox']){
                    const group=src.filter(r=>r.browser===browser);
                    const tr=q(browser).tBodies[0].rows;
                    if(tr.length!==3)throw Error('Missing implementations');
                    const base=+group.find(r=>r.implementation==='js')[stat];
                    for(const [i,impl] of ['js','wasm','wasm_copy'].entries()){
                        const r=group.find(r=>r.implementation===impl);
                        const value=number(tr[i].cells[1].textContent);
                        if(!Number.isFinite(value)||Math.abs(value-Number(r[stat]))>0.000501)throw Error('Browser time');
                        if(i){
                            checkDelta(tr[i].cells[2].textContent,+r[stat],base);
                            checkDelta(active[0].cells[index++].textContent,+r[stat],base);
                        }
                        ++count;
                    }
                }
            }
        }
        return count;
    }""", web)
    assert checks == 156
    page.locator("#showNative").click()
    assert page.locator("#native").is_visible() and page.locator("#browser").is_hidden()
    assert page.locator("#build").input_value() == "gcc-o3"
    assert page.locator("#profile").input_value() == "aligned"
    wanted = [r for r in native if r["build"] == "gcc-o3" and r["phase"] == "build"
              and r["input"] == "records" and r["op"] in {"base", "automatic", "hint", "natural", "lt_matched"}]
    assert sorted(download(page, "#save"), key=lambda r: r["op"]) == sorted(wanted, key=lambda r: r["op"])
    states = page.evaluate("""()=>{
        let n=0;
        for(const b of q('build').options)for(const i of q('sample').options)
        for(const f of q('phase').options)for(const p of q('profile').options){
            b.selected=i.selected=f.selected=p.selected=true;
            render();
            if(q('primary').tBodies[0].rows.length!==5||q('delta').tBodies[0].rows.length!==4)
                throw Error('Missing native rows');
            if(/NaN|Infinity/.test(q('native').textContent))throw Error('Native measurement');
            ++n;
        }
        return n;
    }""")
    assert states == 360
    page.set_viewport_size({"width": 320, "height": 1040})
    for option in range(1, 7):
        page.select_option("#metric", str(option))
        assert page.evaluate("""i=>[...document.querySelectorAll('.scroll tr')].every(row=>
            row.cells[i].offsetWidth && [...row.cells].filter(cell=>cell.offsetWidth).length===2)""", option)
    page.locator("#showBrowser").click()
    assert page.locator("#browser").is_visible() and page.locator("#native").is_hidden()
    assert not errors, errors
    print(f"Verified {checks} browser timings, {states} native views, three CSV exports and both layouts using Chromium {browser.version}.")
    browser.close()
