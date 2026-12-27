/* Portfolio demo adapted from the original Firebase dashboard.
 * Runs entirely offline; no networking, storage or hardware writes. */
"use strict";
const $ = id => document.getElementById(id);
const idealRanges = {
  tomato: {temp:[20,27], humidity:[60,80], moisture:[60,80]},
  cucumber: {temp:[22,28], humidity:[65,85], moisture:[65,85]},
  capsicum: {temp:[20,26], humidity:[55,75], moisture:[55,75]},
  chilli: {temp:[21,29], humidity:[50,70], moisture:[50,70]},
  lettuce: {temp:[15,22], humidity:[55,75], moisture:[60,80]},
};
const demo = {
  sensorData:{temperature:25.7,humidity:68,soilMoisture:1432,soilPercent:67,tankPercent:72,lightDark:false},
  relayStatus:{fan:false,pump:false,light:false}, tankCapacityLiters:200,
  waterUsage:{"2026-08-07":{liters:14.2},"2026-08-08":{liters:17.5},"2026-08-09":{liters:12.4},"2026-08-10":{liters:15.6},"2026-08-11":{liters:19.3},"2026-08-12":{liters:16.8},"2026-08-13":{liters:18.1}}
};
let latest={}, relayState={}, usageHistory={}, capacity=null, isDemo=true;
const finite = v => typeof v === "number" && Number.isFinite(v);
const value = (v,lo,hi) => finite(v) && v >= lo && v <= hi ? v : null;
const fmt = (v,d=1) => finite(v) ? v.toFixed(d) : "—";
function badge(id,text,kind="warn"){
  $(id).textContent=text; $(id).className="sensor-badge "+kind;
}
function rangeBadge(id,v,[lo,hi]){
  if(!finite(v)) return badge(id,"Unavailable");
  badge(id,v<lo?"Low":v>hi?"High":"Normal",v<lo||v>hi?"bad":"ok");
}
function renderSensors(){
  $("valTemp").textContent=fmt(latest.temperature);
  $("valHumidity").textContent=fmt(latest.humidity);
  $("valTank").textContent=fmt(latest.tankPercent,0);
  $("valSoil").textContent=fmt(latest.soilPercent,0);
  $("rawSoil").textContent=finite(latest.soilMoisture)?"Raw ADC: "+latest.soilMoisture:"Raw ADC: —";
  $("valLight").textContent=latest.lightDark===null?"—":latest.lightDark?"Dark":"Bright";
  rangeBadge("badgeTemp",latest.temperature,[18,32]);
  rangeBadge("badgeHumidity",latest.humidity,[50,85]);
  rangeBadge("badgeTank",latest.tankPercent,[15,100]);
  if(finite(latest.soilPercent)) rangeBadge("badgeSoil",latest.soilPercent,[35,85]);
  else badge("badgeSoil","Calibration required");
  if(latest.lightDark===null) badge("badgeLight","Unavailable");
  else badge("badgeLight",latest.lightDark?"Low light":"Bright",latest.lightDark?"warn":"ok");
}
function renderRelays(){
  for(const n of ["fan","pump","light"]){
    const el=$("switch"+n[0].toUpperCase()+n.slice(1));
    el.classList.toggle("on",relayState[n]===true);
    el.setAttribute("aria-pressed",String(relayState[n]===true));
    el.disabled=!isDemo;
    el.title=isDemo?"Simulated control":"Read-only imported snapshot";
  }
}
function toggleRelay(name){
  if(!isDemo || !["fan","pump","light"].includes(name))return;
  relayState[name]=!relayState[name];renderRelays();
}
function predictTomorrowUsage(days){
  if(!days.length)return null;
  return days.reduce((sum,v,i)=>sum+v*(i+1),0)/(days.length*(days.length+1)/2);
}
function drawChart(labels,values){
  const canvas=$("usageChart"),ctx=canvas.getContext("2d");
  const w=Math.max(250,canvas.clientWidth),h=Math.max(150,canvas.clientHeight);
  const ratio=window.devicePixelRatio||1;
  canvas.width=w*ratio;canvas.height=h*ratio;ctx.scale(ratio,ratio);
  ctx.clearRect(0,0,w,h);
  ctx.font="11px monospace";ctx.fillStyle="#B7C2BA";
  if(!values.length){ctx.fillText("No daily water-usage history available",16,32);return;}
  const max=Math.max(1,...values)*1.2, left=40,right=14,top=24,bottom=27,plot=h-top-bottom;
  ctx.strokeStyle="#35443B";ctx.lineWidth=1;
  for(let i=0;i<=4;i++){const y=top+plot*(1-i/4);ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(w-right,y);ctx.stroke();ctx.fillStyle="#8FA098";ctx.fillText((max*i/4).toFixed(0),5,y+3);}
  const slot=(w-left-right)/values.length;
  values.forEach((v,i)=>{const bar=Math.min(44,slot*.55),x=left+slot*(i+.5),height=plot*v/max;
    ctx.fillStyle=i===values.length-1?"#C98A46":"#3F92A6";ctx.fillRect(x-bar/2,top+plot-height,bar,height);
    ctx.fillStyle="#C7D2CA";ctx.textAlign="center";ctx.fillText(v.toFixed(1),x,top+plot-height-6);ctx.fillText(labels[i].slice(5),x,h-7);ctx.textAlign="left";
  });
}
function updateWaterPrediction(){
  const dates=Object.keys(usageHistory).sort().slice(-7), values=dates.map(d=>usageHistory[d]);
  const pred=predictTomorrowUsage(values);
  const days=finite(pred)&&pred>0&&finite(capacity)&&finite(latest.tankPercent)?capacity*latest.tankPercent/100/pred:null;
  $("statToday").textContent=fmt(values.at(-1))+" L";
  $("statPredicted").textContent=fmt(pred)+" L";
  $("statDays").textContent=fmt(days)+" d";
  drawChart(dates,values);
}
function deviation(v,[lo,hi]){
  return finite(v)?Math.min(Math.abs(v-(lo+hi)/2)/((hi-lo)/2),2):null;
}
function setFactor(prefix,v){
  const pct=finite(v)?Math.min(v*50,100):null;
  $(prefix+"Pct").textContent=fmt(pct,0)+"%";
  const fill=$(prefix+"Bar");fill.style.width=(pct??0)+"%";
  fill.style.background=pct<30?"var(--leaf)":pct<70?"var(--clay)":"var(--stress)";
}
function updateStress(){
  const ranges=idealRanges[$("cropSelect").value]||idealRanges.tomato;
  const t=deviation(latest.temperature,ranges.temp),h=deviation(latest.humidity,ranges.humidity),m=deviation(latest.soilPercent,ranges.moisture);
  const el=$("stressBadge");
  if([t,h,m].some(v=>v===null)){
    el.textContent="Insufficient calibrated data";el.className="stress-badge medium";
  }else{
    const score=.3*t+.2*h+.5*m;
    el.textContent=score>=.7?"High estimated stress":score>=.3?"Medium estimated stress":"Low estimated stress";
    el.className="stress-badge "+(score>=.7?"high":score>=.3?"medium":"healthy");
  }
  setFactor("factTemp",t);setFactor("factHum",h);setFactor("factMoist",m);
}
function displaySnapshot(input,simulated){
  if(!input||typeof input!=="object"||!input.sensorData||typeof input.sensorData!=="object")throw Error("Expected sensorData object");
  const s=input.sensorData;
  latest={temperature:value(s.temperature,-40,80),humidity:value(s.humidity,0,100),soilMoisture:value(s.soilMoisture,0,4095),soilPercent:value(s.soilPercent,0,100),tankPercent:value(s.tankPercent,0,100),lightDark:typeof s.lightDark==="boolean"?s.lightDark:null};
  relayState=Object.fromEntries(["fan","pump","light"].map(n=>[n,input.relayStatus?.[n]===true]));
  usageHistory={};
  for(const [date,record] of Object.entries(input.waterUsage||{}))
    if(/^\d{4}-\d{2}-\d{2}$/.test(date)&&finite(record?.liters)&&record.liters>=0)usageHistory[date]=record.liters;
  capacity=value(input.tankCapacityLiters,0.01,100000);
  isDemo=simulated;
  $("connText").textContent=simulated?"Demo • synthetic":"Snapshot • read only";
  $("connStatusMsg").textContent=simulated?"● Sample data; no hardware connected":"● Local snapshot; relay controls disabled";
  $("connStatusMsg").className="conn-status on";
  $("connDot").classList.toggle("offline",!simulated);
  renderSensors();renderRelays();updateStress();updateWaterPrediction();
}
$("connectBtn").addEventListener("click",()=>{$("snapshotInput").value="";displaySnapshot(demo,true);});
$("snapshotInput").addEventListener("change",async e=>{
  const file=e.target.files[0];if(!file)return;
  try{if(file.size>1_000_000)throw Error("Choose a JSON file under 1 MB");
    displaySnapshot(JSON.parse(await file.text()),false);
  }catch(err){$("connStatusMsg").textContent="● Invalid snapshot: "+err.message;$("connStatusMsg").className="conn-status err";}
});
window.addEventListener("resize",updateWaterPrediction);
displaySnapshot(demo,true);
