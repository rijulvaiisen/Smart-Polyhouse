"use strict";
// Uses only Node standard modules. Executes actual dashboard JavaScript against a minimal DOM.
const assert=require("node:assert/strict"),fs=require("node:fs"),vm=require("node:vm"),path=require("node:path");
const root=path.resolve(__dirname,"..");
const markup=fs.readFileSync(path.join(root,"dashboard/index.html"),"utf8");
const ids=new Set([...markup.matchAll(/id="([^"]+)"/g)].map(x=>x[1]));
const elements={};
function el(id){
  assert(ids.has(id),"Missing dashboard element "+id);
  if(!elements[id]){
    const attrs={},classes=new Set(),handlers={};
    elements[id]={textContent:"",value:id==="cropSelect"?"tomato":"",style:{},disabled:false,handlers,
      setAttribute:(k,v)=>attrs[k]=v,getAttribute:k=>attrs[k],classList:{toggle:(c,b)=>b?classes.add(c):classes.delete(c),contains:c=>classes.has(c)},
      addEventListener:(event,fn)=>handlers[event]=fn,clientWidth:500,clientHeight:220,
      getContext:()=>new Proxy({},{get:()=>()=>{},set:()=>true})};
  }
  return elements[id];
}
const context=vm.createContext({document:{getElementById:el},window:{devicePixelRatio:1,addEventListener(){}},console});
vm.runInContext(fs.readFileSync(path.join(root,"dashboard/app.js"),"utf8"),context);
const run=code=>vm.runInContext(code,context);
assert.equal(el("valTemp").textContent,"25.7");
assert.equal(el("valSoil").textContent,"67");
assert.equal(el("rawSoil").textContent,"Raw ADC: 1432");
assert.equal(el("statPredicted").textContent,"16.9 L");
assert.equal(el("stressBadge").textContent,"Medium estimated stress");
run("toggleRelay('fan')");assert.equal(el("switchFan").getAttribute("aria-pressed"),"true");
el("connectBtn").handlers.click();assert.equal(el("switchFan").getAttribute("aria-pressed"),"false");
const source=fs.readFileSync(path.join(root,"examples/synthetic-snapshot.json"),"utf8");
run("displaySnapshot("+source+",false)");
assert(el("switchPump").disabled);
run("toggleRelay('pump')");assert.equal(el("switchPump").getAttribute("aria-pressed"),"false");
run("displaySnapshot({sensorData:{soilMoisture:1234}},false)");
assert.equal(el("valSoil").textContent,"—");
assert.equal(el("rawSoil").textContent,"Raw ADC: 1234");
assert.equal(el("stressBadge").textContent,"Insufficient calibrated data");
assert.throws(()=>run("displaySnapshot({},false)"));
assert(!/fetch\(|XMLHttpRequest|https?:\/\//.test(fs.readFileSync(path.join(root,"dashboard/app.js"),"utf8")));
assert(!/<script[^>]+src="https?:\/\//.test(markup));
console.log("PASS: sample data, chart math, relay simulation, read-only import state, raw/calibrated ADC guard, missing data, no dashboard network APIs.");
