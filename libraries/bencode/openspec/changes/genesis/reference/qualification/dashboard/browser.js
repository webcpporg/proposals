// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

// The two suites have separate inputs, controls and units.
const engines = ['chrome','firefox'];
const implementations = ['js','wasm','wasm_copy'];
const fixtureNames = {
  records:'1,024 objects', small:'Small object', binary:'Large binary payload',
  ping:'DHT ping', large:'large.torrent', v2_hybrid:'v2_hybrid.torrent',
  v2_multiple_files:'v2_multiple_files.torrent'
};
const taskNames = {decode:'Decode',encode:'Encode',roundtrip:'Round trip',extract:'Extract'};
const casesFor = task => task==='extract'
  ? ['ping','large','v2_hybrid','v2_multiple_files'] : ['records','small','binary'];
const intro = q('subtitle').textContent;
function suite(native){
    q('native').hidden = !native;
    q('browser').hidden = native;
    q('showBrowser').setAttribute('aria-pressed', String(!native));
    q('showNative').setAttribute('aria-pressed', String(native));
    q('subtitle').textContent = native
        ? 'Measure direct scalar writes, inlining and an 8,192-slot capacity estimate. Compare WebCPP with libtorrent on the same input and task.'
        : intro;
}
q('showBrowser').addEventListener('click',()=>suite(false));
q('showNative').addEventListener('click',()=>suite(true));

function fixtures(selected){
    const inputs = casesFor(q('task').value);
    q('fixture').replaceChildren(...inputs.map(x=>new Option(fixtureNames[x],x)));
    if(inputs.includes(selected))q('fixture').value=selected;
}
function browserRows(all){
    const tasks = all ? Object.keys(taskNames) : [q('task').value];
    return tasks.flatMap(task=>(all ? casesFor(task) : [q('fixture').value]).flatMap(input=>
        engines.flatMap(engine=>implementations.map(impl=>web[engine][task][input][impl]))));
}
function exportWeb(all){
    const rows = browserRows(all), cols = Object.keys(rows[0]);
    const quote = x=>'"'+String(x).replaceAll('"','""')+'"';
    const lines = [cols,...rows.map(r=>cols.map(c=>r[c]))];
    const file = new Blob([lines.map(line=>line.map(quote).join(',')).join('\r\n')+'\r\n'],
        {type:'text/csv;charset=utf-8'});
    const a=document.createElement('a');
    a.href=URL.createObjectURL(file);
    a.download='bencode-browser-'+(all?'all':q('task').value+'-'+q('fixture').value)+'.csv';
    a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),1000);
}
q('webExport').addEventListener('click',()=>exportWeb(false));
q('allExport').addEventListener('click',()=>exportWeb(true));

function matrix(stat){
    let html='';
    for(const [task,title] of Object.entries(taskNames)){
        const list=casesFor(task);
        for(const input of list){
            const active=task===q('task').value && input===q('fixture').value;
            const cls=(input===list[0]?'group ':'')+(active?'active':'');
            html+='<tr class="'+cls+'"><th scope="row"><button type="button" data-task="'+task+
                '" data-input="'+input+'" aria-pressed="'+active+'"><span>'+title+'</span>'+
                fixtureNames[input]+'</button></th>';
            for(const engine of engines){
                const group=web[engine][task][input];
                for(const impl of ['wasm','wasm_copy'])html+=percentage(+group[impl][stat],+group.js[stat]);
            }
            html+='</tr>';
        }
    }
    q('matrix').tBodies[0].innerHTML=html;
}
function browserReport(){
    const task=q('task').value,input=q('fixture').value,stat=q('stat').value;
    const measure=stat==='median_us'?'Median':'p95';
    const sample=web.chrome[task][input].js;
    const max=Math.max(...browserRows(false).map(row=>+row[stat]));
    q('webMeta').textContent=fixtureNames[input]+' · '+fmt(sample.bytes)+' wire bytes · '+measure+' time per document';
    q('webScope').textContent={
        decode:'Read the encoded bytes and construct a result in each implementation’s own runtime.',
        encode:'Serialize an existing record or collection into Bencode bytes.',
        roundtrip:'Decode the input and encode the resulting data back into Bencode in one timed operation.',
        extract:'Read the encoded input and return '+(input==='ping'?'a.id':'info.name')+' as bytes.'
    }[task];
    q('copyScope').textContent={
        decode:'Encoded input moves into WebAssembly.',
        encode:'Encoded output moves back to JavaScript.',
        roundtrip:'Input moves into WebAssembly and re-encoded output moves back to JavaScript.',
        extract:'Input moves into WebAssembly and the selected bytes move back to JavaScript.'
    }[task];
    q('modelScope').textContent=task==='extract'
        ? 'Both return the same field as bytes. WebCPP builds a borrowed index and selects the field. JavaScript decodes the entire object first. This check covers only the selected bytes.'
        : 'WebCPP uses a known record schema'+(task==='encode'?'':' with parse_into')+
          '. WebTorrent bencode 4.0.1 uses dynamic JavaScript objects. The input and task match, while the in-memory models differ.';
    q('matrixStat').textContent=measure+' time change from JavaScript.';
    const labels={js:['WebTorrent','JavaScript · 4.0.1'],wasm:['WebCPP','Wasm · resident'],wasm_copy:['WebCPP','Wasm · with copies']};
    for(const engine of engines){
        const group=web[engine][task][input];
        q(engine+'Version').textContent=group.js.version+' · '+fmt(group.js.blocks)+' blocks';
        const header='<thead><tr><th scope="col">Library</th><th scope="col">'+measure+' · µs</th><th scope="col">vs. JS</th></tr></thead>';
        q(engine).innerHTML=header+'<tbody>'+implementations.map(impl=>{
            const [label,sub]=labels[impl], time=+group[impl][stat];
            const delta=impl==='js'?'<td class="same">Baseline</td>':percentage(time,+group.js[stat]);
            return '<tr class="'+impl+'"><th scope="row">'+label+'<span>'+sub+'</span></th>'+
                '<td class="bar"><b>'+fmt(time,time<1?5:3)+'</b><i aria-hidden="true" style="--pc:'+(100*time/max)+'%"></i></td>'+
                delta+'</tr>';
        }).join('')+'</tbody>';
    }
    matrix(stat);
}
q('matrix').addEventListener('click',event=>{
    const target=event.target.closest('button');
    if(!target)return;
    q('task').value=target.dataset.task;
    fixtures(target.dataset.input);
    browserReport();
    q('task').focus({preventScroll:true});
    q('browser').scrollIntoView({block:'start'});
});
q('task').addEventListener('change',()=>{fixtures(q('fixture').value);browserReport();});
q('fixture').addEventListener('change',browserReport);
q('stat').addEventListener('change',browserReport);
fixtures('records');
browserReport();
