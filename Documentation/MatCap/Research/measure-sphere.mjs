// Run with Node.js 22+ against a dedicated Edge/Chromium DevTools port.
import { mkdir, writeFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";

const port = Number(process.argv[2]);
if (!Number.isInteger(port) || port < 1 || port > 65535) {
  throw new Error("Usage: node measure-sphere.mjs <local DevTools port>");
}
const tabs = await (await fetch("http://127.0.0.1:"+port+"/json/list")).json();
const labURL = new URL("SphereLab.html",import.meta.url).href;
const page = tabs.find(tab => tab.type==="page" && (tab.url==="about:blank" || tab.url===labURL));
if (!page) throw new Error("Start a dedicated browser with an about:blank tab.");
const ws = new WebSocket(page.webSocketDebuggerUrl);
await new Promise((resolve,reject) => {
  ws.addEventListener("open",resolve,{once:true});
  ws.addEventListener("error",reject,{once:true});
});

let id = 0;
const pending = new Map();
ws.addEventListener("message",({data}) => {
  const reply = JSON.parse(data);
  const task = pending.get(reply.id);
  if (!task) return;
  pending.delete(reply.id);
  if (reply.error) task.reject(new Error(reply.error.message));
  else task.resolve(reply.result);
});
function command(method,params={}) {
  return new Promise((resolve,reject) => {
    pending.set(++id,{resolve,reject});
    ws.send(JSON.stringify({id,method,params}));
  });
}
async function evaluate(expression) {
  const reply = await command("Runtime.evaluate",{expression,returnByValue:true,awaitPromise:true});
  if (reply.exceptionDetails) throw new Error(reply.exceptionDetails.exception?.description||reply.exceptionDetails.text);
  return reply.result.value;
}

function measure() {
  const {render,size,renderer,floatReadback} = sphereLab;
  if (!floatReadback || /swiftshader|software|warp|basic render/i.test(renderer)) {
    throw new Error("Hardware WebGL and floating-point color readback required: "+renderer);
  }
  const center = (size-1)/2;
  const get = (pixels,x=center,y=center) => Array.from(pixels.slice(4*(y*size+x),4*(y*size+x)+3));
  const frame = p => render({mode:0,weight:1,...p},true);
  const probe = p => get(frame(p));
  const near = (a,b,tolerance=0.006) => Math.abs(a-b)<=tolerance;
  const same = (a,b,tolerance=0.00001) => a.every((v,i)=>near(v,b[i],tolerance));
  const rounded = values => values.map(v=>Number(v.toFixed(6)));
  const checks = [];
  const check = (name,pass,readback) => checks.push({name,pass,readback});

  const base = probe({enabled:0});
  const gray = probe({pattern:"gray"});
  const half = probe({pattern:"gray",weight:0.5});
  check("disable, zero weight and missing texture return base",same(base,probe({weight:0}))&&same(base,probe({pattern:"none"})),
    {base:rounded(base),half:rounded(half),full:rounded(gray)});
  check("half weight is exact coverage interpolation",same(half,base.map((v,i)=>(v+gray[i])/2)),{red:rounded([base[0],half[0],gray[0]])});

  const modes = ["Replace","Add","Multiply","Screen"].map((mode,i)=>{
    const rgb = probe({pattern:"gray",mode:i});
    const expected = base.map((v,j)=>[gray[j],v+gray[j],v*gray[j],v+(1-v)*gray[j]][i]);
    return {mode,rgb:rounded(rgb),pass:same(rgb,expected)};
  });
  check("four blend equations",modes.every(m=>m.pass),modes);
  const hdr = probe({pattern:"gray",mode:1,intensity:4});
  const blackMultiply = probe({pattern:"gray",mode:2,intensity:0});
  const tint = probe({pattern:"gray",tint:"#ff8000"});
  check("intensity scales source, tint is decoded sRGB, coverage stays separate",hdr[0]>2&&same(blackMultiply,[0,0,0])&&
    near(tint[0],gray[0])&&near(tint[1],gray[1]*0.21586)&&near(tint[2],0),
    {addAtIntensity4:rounded(hdr),multiplyAtIntensity0:rounded(blackMultiply),tintFF8000:rounded(tint)});

  const x = center+32;
  const uvOf = p => get(frame({pattern:"uv",...p}),x,center);
  const normalUV=uvOf({}), scaled=uvOf({scaleX:2}), minimumScale=uvOf({scaleX:0.25});
  const shifted=uvOf({offsetX:0.15}), rotated=uvOf({rotation:90});
  const yProbe=p=>get(frame({pattern:"uv",...p}),center,x);
  const vertical=yProbe({}), verticalScaled=yProbe({scaleY:2});
  const clamped=uvOf({scaleX:4,offsetX:0.5});
  check("UV scale, offset, quarter turn and clamp",near(scaled[0],0.5+2*(normalUV[0]-0.5))&&
    near(minimumScale[0],0.5+0.25*(normalUV[0]-0.5))&&near(verticalScaled[1],0.5+2*(vertical[1]-0.5))&&
    near(shifted[0],normalUV[0]+0.15)&&near(rotated[0],0.5)&&near(rotated[1],normalUV[0])&&clamped[0]>0.99,
    {original:rounded(normalUV),scale2:rounded(scaled),scale025:rounded(minimumScale),vertical:rounded([vertical[1],verticalScaled[1]]),
      offset015:rounded(shifted),rotate90:rounded(rotated),clamped:rounded(clamped)});

  const masked=frame({pattern:"gray",channel:0}), inverted=frame({pattern:"gray",channel:0,invert:1});
  const left=probe({pattern:"gray",channel:4}), halfMask=get(frame({pattern:"gray",channel:0,maskStrength:0.5}),center-30,center);
  const green=frame({pattern:"gray",channel:1});
  check("mesh mask channel, inversion, strength and empty mask",same(get(masked,center-30,center),base)&&same(get(masked,center+30,center),gray)&&
    same(get(inverted,center-30,center),gray)&&same(halfMask,half)&&same(left,gray)&&same(probe({pattern:"gray",channel:4,invert:1}),gray)&&
    same(get(green,center,center+30),base)&&same(get(green,center,center-30),gray),
    {maskLeft:rounded(get(masked,center-30,center)),maskRight:rounded(get(masked,center+30,center)),halfMaskLeft:rounded(halfMask),
      greenTop:rounded(get(green,center,center+30)),greenBottom:rounded(get(green,center,center-30))});

  const influence=[0,0.5,1].map(normalInfluence => probe({pattern:"uv",normalTilt:1,normalInfluence})[0]);
  check("normal influence moves UV monotonically",near(influence[0],0.5)&&influence[1]>influence[0]+0.1&&influence[2]>influence[1]+0.1,
    {centerURGB:rounded(influence)});

  const offAxis = perspective => frame({pattern:"uv",camera:1,axis:0.7,perspective});
  const projectedX = center+58;
  const offU = [0,0.5,1].map(value=>get(offAxis(value),projectedX,center)[0]);
  const ortho = [0,1].map(value=>uvOf({perspective:value}));
  check("off-axis correction recenters in perspective and is inert in orthographic",Math.abs(offU[2]-0.5)<Math.abs(offU[0]-0.5)-0.04&&
    near(offU[1],(offU[0]+offU[2])/2)&&same(...ortho),{offAxisU:rounded(offU),orthographicU:ortho.map(v=>v[0])});

  function contrast(pixels) {
    let total = 0, count = 0;
    for (let y=92;y<165;y++) {
      for (let x=92;x<165;x++) {
        total += Math.abs(pixels[4*(y*size+x)]-pixels[4*(y*size+x+1)]);
        count++;
      }
    }
    return total/count;
  }
  const mip = [0,1,2,4,8].map(blur => contrast(frame({pattern:"grid",blur})));
  check("higher mip removes high-frequency texture detail",mip[0]>0.15&&mip[2]<mip[0]&&mip[3]<mip[0]*0.05&&mip[4]<0.001,
    {levels:[0,1,2,4,8],meanAdjacentRedDifference:rounded(mip)});

  function contribution(integration,light) {
    const p={pattern:"gray",mode:1,integration,light};
    return probe(p)[0]-probe({...p,enabled:0})[0];
  }
  const lit=[-2,0.2].map(light=>contribution(1,light));
  const independentlyAdded=[-2,0.2].map(light=>contribution(2,light));
  check("simulated light changes base-color contribution while emissive addition stays fixed",
    lit[1]>lit[0]+0.15&&near(independentlyAdded[0],independentlyAdded[1],0.00001),
    {baseColorRedDelta:rounded(lit),emissiveRedDelta:rounded(independentlyAdded)});

  const cells = [
    ["Source", {enabled:0,weight:0.75,integration:2}], ["Gloss / Add", {weight:0.75,integration:2}],
    ["Silk / Add", {pattern:"silk",weight:0.75,integration:2}], ["Normal influence 1", {normalTilt:1,weight:0.75,integration:2}],
    ["Centered UV", {offsetX:0}], ["U offset +0.15", {offsetX:0.15}], ["UV scale X 2", {scaleX:2}], ["UV rotation +90", {rotation:90}],
    ["Grid / Mip 0", {pattern:"grid",blur:0,weight:1,mode:0}], ["Grid / Mip 2", {pattern:"grid",blur:2,weight:1,mode:0}],
    ["Grid / Mip 4", {pattern:"grid",blur:4,weight:1,mode:0}], ["Mesh mask / R", {channel:0}],
  ];
  const sheet = document.createElement("canvas");
  const tileWidth=208,tileHeight=231;
  sheet.width=tileWidth*4;
  sheet.height=tileHeight*3;
  const painter = sheet.getContext("2d");
  painter.fillStyle="#171b22";
  painter.fillRect(0,0,sheet.width,sheet.height);
  painter.font="16px system-ui";
  painter.textAlign="center";
  for (const [i,[label,options]] of cells.entries()) {
    const x=(i%4)*tileWidth, y=Math.floor(i/4)*tileHeight;
    painter.drawImage(render(options),x,y,tileWidth,tileWidth);
    painter.fillStyle="#e5e9ef";
    painter.fillText(label,x+tileWidth/2,y+tileHeight-7);
  }
  return {renderer,userAgent:navigator.userAgent,resolution:[size,size],textureResolution:[256,256],
    framebuffer:"RGBA32F linear",checks,sheet:sheet.toDataURL("image/png")};
}

try {
  await command("Page.enable");
  await command("Page.navigate",{url:labURL});
  for (let attempt=0;attempt<40;attempt++) {
    if (await evaluate("Boolean(window.sphereLab)")) break;
    if (attempt===39) throw new Error("SphereLab did not initialize. Inspect the browser console.");
    await new Promise(resolve=>setTimeout(resolve,150));
  }
  const {sheet,...result} = await evaluate("("+measure.toString()+")()");
  const evidence = new URL("Evidence/",import.meta.url);
  await mkdir(evidence,{recursive:true});
  await writeFile(new URL("SphereComparisons.png",evidence),Buffer.from(sheet.split(",")[1],"base64"));
  await writeFile(new URL("Measurements.json",evidence),JSON.stringify(result,null,2)+"\n");
  console.log(fileURLToPath(new URL("Measurements.json",evidence)));
  for (const check of result.checks) console.log((check.pass?"PASS ":"FAIL ")+check.name);
  process.exitCode = Number(result.checks.some(check=>!check.pass));
} finally {
  ws.close();
}
