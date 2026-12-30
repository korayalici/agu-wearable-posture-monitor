"use strict";
const $ = id => document.getElementById(id);
const labels = {calibrating:"Calibrating", moving:"Moving", upright:"Upright", deviation:"Deviation", slouch:"Persistent slouch"};
const help = {calibrating:"Stay still in a neutral position.", moving:"Motion detected; alert timer paused/reset.", upright:"Within the calibrated range.", deviation:"Outside ±10°; waiting for five seconds.", slouch:"Sustained deviation. Return to neutral posture."};
let history = [];
function plot() {
  const canvas = $("plot"), dpr = window.devicePixelRatio || 1;
  const w = canvas.clientWidth, h = canvas.clientHeight;
  canvas.width = Math.round(w*dpr); canvas.height = Math.round(h*dpr);
  const ctx = canvas.getContext("2d"); ctx.scale(dpr,dpr);
  const left=44,right=w-12,top=12,bottom=h-28;
  const limit=Math.max(20, Math.ceil(Math.max(0,...history.flatMap(r=>[Math.abs(r.pitch),Math.abs(r.roll)]))/10)*10);
  const end=history.length ? history[history.length-1].received_at : Date.now()/1000, start=end-60;
  const x=t=>left+(t-start)/60*(right-left), y=v=>bottom-(v+limit)/(2*limit)*(bottom-top);
  ctx.font="12px system-ui"; ctx.fillStyle="#586c72"; ctx.textAlign="right";
  for(const v of [-limit,-limit/2,0,limit/2,limit]){
    ctx.strokeStyle="#dce6e2"; ctx.beginPath();ctx.moveTo(left,y(v));ctx.lineTo(right,y(v));ctx.stroke();ctx.fillText(v+"°",left-7,y(v)+4);
  }
  ctx.strokeStyle="#b18d54"; ctx.setLineDash([5,5]);
  for(const v of [-10,10]){ctx.beginPath();ctx.moveTo(left,y(v));ctx.lineTo(right,y(v));ctx.stroke();}
  ctx.setLineDash([]);ctx.textAlign="center";
  for(const sec of [60,45,30,15,0]) ctx.fillText(sec===0?"now":"−"+sec+"s",x(end-sec),h-8);
  ctx.save();ctx.beginPath();ctx.rect(left,top,right-left,bottom-top);ctx.clip();
  for(const [key,color] of [["pitch","#047d75"],["roll","#3262b5"]]){
    ctx.strokeStyle=color;ctx.lineWidth=2;ctx.beginPath();let started=false, lastTime=null;
    for(const r of history){if(r.received_at<start)continue;const px=x(r.received_at),py=y(r[key]);if(!started || r.received_at-lastTime>2){ctx.moveTo(px,py);started=true;}else ctx.lineTo(px,py);lastTime=r.received_at;}
    ctx.stroke();
  }
  ctx.restore();
  if(!history.length){ctx.fillStyle="#586c72";ctx.fillText("Waiting for telemetry",w/2,h/2);}
}
async function refresh(){
  try{
    const response=await fetch("/api/readings",{cache:"no-store"});
    if(!response.ok) throw Error("HTTP error");
    const data=await response.json();history=data.readings;
    $("demo").hidden=!data.demo;
    const r=history[history.length-1];
    if(r){
      const live=Date.now()/1000-r.received_at<3;
      $("connection").textContent=live?(data.demo?"Demo running":"Device reporting"):"Device offline · last reading";
      $("connection").classList.toggle("live",live);
      $("state").textContent=labels[r.state];$("state").closest("article").dataset.state=r.state;
      $("stateHelp").textContent=(live?"":"Last known state: ")+help[r.state];
      $("pitch").textContent=r.pitch.toFixed(1)+"°";$("roll").textContent=r.roll.toFixed(1)+"°";
      $("acc").textContent=r.acc_norm.toFixed(2)+" g";$("gyro").textContent=r.gyro_norm.toFixed(1)+" °/s";
      $("last").textContent=new Date(r.received_at*1000).toLocaleTimeString();
    }
    plot();
  }catch(e){$("connection").textContent="Server unavailable";$("connection").classList.remove("live");}
  finally{window.setTimeout(refresh,1000);}
}
window.addEventListener("resize",plot); plot();refresh();
