#pragma once

// Wireless firmware update page, served from the board at /update (the hotspot has
// no internet, so everything is in this one page).
//
// It only changes what the user sees: the upload itself still goes to the stock
// HTTPUpdateServer (POST /update), and the plain stock form stays at /update-basic.
// Success is never taken from the upload reply: the page waits for the board to
// come back and compares /status (build, partition, boot_id, trial) with what it
// read before the upload.
//
// tests/mock_board.py serves this page on a computer and fakes every outcome.

#include <Arduino.h>

namespace UpdatePage {

static const char LOGIN_FAILED_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>登录失败 Login failed</title>
<style>body{font-family:system-ui,sans-serif;max-width:420px;margin:40px auto;padding:0 20px;line-height:1.6}</style></head>
<body><h2>登录失败 / Login failed</h2>
<p>用户名或密码不对，固件没有被改动。刷新本页后重新输入（见 include/ota_secret.h）。</p>
<p>Wrong user name or password. Nothing was changed. Reload this page and sign in again.</p>
<p><a href="/update">重试 Try again</a></p></body></html>)HTML";

static const char HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="zh">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>TI-84 固件升级</title>
<link rel="icon" href="data:,">
<style>
:root{--page:#eef0f3;--text:#1a2130;--soft:#5b6475;--line:#cfd4dd;--case:#232d42;--lcd:#c6d0b8;--ink:#17201a;--ok:#14693a;--bad:#a8201a;--warn:#f0b429;--btn:#24447a}
@media (prefers-color-scheme:dark){:root{--page:#12161f;--text:#e6e9ef;--soft:#9aa3b5;--line:#2c3446;--case:#2a3550;--btn:#4a74bd}}
*{box-sizing:border-box}
body{margin:0;background:var(--page);color:var(--text);font:16px/1.5 system-ui,-apple-system,"PingFang SC","Microsoft YaHei",sans-serif}
main{max-width:480px;margin:0 auto;padding:16px 16px 40px}
h1{font-size:19px;margin:0 0 2px}
.en{display:block;color:var(--soft);font-size:.86em;font-weight:400}
#running{margin:0 0 12px;font-size:13px;color:var(--soft);overflow-wrap:anywhere}

/* The one loud element: a calculator screen that states the outcome. */
.bezel{background:var(--case);border-radius:18px 18px 28px 28px;padding:12px 12px 18px}
#screen{background:var(--lcd);color:var(--ink);border-radius:6px;padding:16px 14px;min-height:190px;overflow-wrap:anywhere}
#screen.ok{background:var(--ok);color:#fff}
#screen.bad{background:var(--bad);color:#fff}
#screen.warn{background:var(--warn);color:#201600}
#screen .en{color:inherit;opacity:.85}
#mark{font:700 44px/1 ui-monospace,Menlo,Consolas,monospace;height:44px}
#title{font-size:25px;line-height:1.3;margin:8px 0 6px;font-weight:700}
#body{margin:10px 0 0}
#body p{margin:8px 0}
#body ol{margin:8px 0;padding-left:22px}
#body li{margin:6px 0}

#bar{margin-top:12px}
progress{width:100%;height:18px;accent-color:var(--btn)}
#pct{font-variant-numeric:tabular-nums;font-size:13px}

#steps{list-style:none;margin:18px 0;padding:0}
#steps li{display:flex;gap:10px;align-items:flex-start;padding:5px 0;color:var(--soft)}
#steps li i{flex:none;width:22px;height:22px;border:2px solid var(--line);border-radius:4px;font:700 14px/18px ui-monospace,monospace;text-align:center;font-style:normal;margin-top:1px}
#steps li .en{display:inline;margin-left:6px}
#steps li.done{color:var(--text)}
#steps li.done i{background:var(--ok);border-color:var(--ok);color:#fff}
#steps li.now{color:var(--text);font-weight:700}
#steps li.now i{border-color:var(--btn);background:var(--btn);color:#fff}
#steps li.fail{color:var(--text);font-weight:700}
#steps li.fail i{background:var(--bad);border-color:var(--bad);color:#fff}

#pick{border-top:1px solid var(--line);padding-top:14px}
input[type=file]{width:100%;padding:12px;border:2px dashed var(--line);border-radius:8px;color:inherit;font:inherit}
#fileinfo{margin:10px 0;overflow-wrap:anywhere}
#fileinfo.bad{border-left:4px solid var(--bad);padding-left:10px}
#fileinfo.warn{border-left:4px solid var(--warn);padding-left:10px}
label.agree{display:flex;gap:10px;margin:10px 0;align-items:flex-start}
label.agree input{width:20px;height:20px;flex:none}
button{width:100%;min-height:50px;margin-top:8px;border:0;border-radius:8px;background:var(--btn);color:#fff;font:700 17px system-ui,sans-serif;cursor:pointer}
button:disabled{opacity:.4;cursor:default}
button.plain{background:transparent;color:inherit;border:2px solid var(--line)}
:focus-visible{outline:3px solid var(--warn);outline-offset:2px}
footer{margin-top:26px;font-size:13px;color:var(--soft)}
a{color:inherit}
[hidden]{display:none!important}
</style>
</head>
<body>
<main>
<h1>TI-84 固件升级<span class="en">Wireless firmware update</span></h1>
<p id="running">正在读取板子状态… Reading the board…</p>

<noscript><p>浏览器没开 JavaScript，请用<a href="/update-basic">基础上传页</a>。JavaScript is off: use the <a href="/update-basic">basic upload page</a>.</p></noscript>

<div class="bezel">
<section id="screen" role="status" aria-live="polite">
<div id="mark" aria-hidden="true">&gt;_</div>
<div id="title"></div>
<div id="body"></div>
<div id="bar" hidden><progress id="prog" max="100" value="0"></progress><div id="pct"></div></div>
</section>
</div>

<ol id="steps"></ol>

<div id="pick">
<input type="file" id="file" accept=".bin" aria-label="选择固件文件 firmware.bin">
<div id="fileinfo"></div>
<label class="agree" id="agreebox" hidden><input type="checkbox" id="agree"><span>我确定要上传这个文件<span class="en">Upload this file anyway</span></span></label>
<button id="go" disabled>上传固件 Upload firmware</button>
</div>
<button id="again" class="plain" hidden>重新开始 Start over</button>

<footer>页面出问题时用<a href="/update-basic">基础上传页</a>。<span class="en">If this page misbehaves, use the basic upload page.</span></footer>
</main>

<script>
(function(){
"use strict";
// Times in milliseconds. The mock board shortens them for testing.
var T={poll:2000,request:4000,stall:20000,reply:60000,hint:6000,backAuto:120000,backManual:300000};

var MAX_APP=0x330000, MIN_APP=256*1024, KEY="ti84ota";
var STEPS=[["选好文件","File checked"],["上传","Uploading"],["写入闪存","Writing"],["重启","Rebooting"],
  ["重新连接","Reconnecting"],["核对版本","Verifying"],["试用期后确认","Confirmed"]];

var $=function(id){return document.getElementById(id);};
var status=null;      // last /status answer
var file=null;        // checked file: {name,size,build,blob}
var job=null;         // the update in progress
var timer=null, xhr=null, watchdog=null, asking=false;

function esc(s){return String(s).replace(/[&<>"']/g,function(c){return "&#"+c.charCodeAt(0)+";";});}
function both(zh,en){return "<p>"+zh+"<span class=\"en\">"+en+"</span></p>";}
function kb(n){return (n/1024).toFixed(0)+" KB";}
function hotspot(){
  if(location.hostname==="192.168.4.1")return "TI84";
  if(location.hostname==="192.168.8.1")return "TI84CAM";
  return "";
}
function rejoinText(){
  var h=hotspot();
  return h?["把手机或电脑的 Wi-Fi 重新连到 <b>"+h+"</b>，然后回到这一页（不用刷新）。",
            "Rejoin the "+h+" Wi-Fi, then come back to this page (no reload needed)."]
          :["确认手机或电脑和板子还在同一个 Wi-Fi 里，然后回到这一页。",
            "Make sure you are on the same Wi-Fi as the board, then come back to this page."];
}

// ---- drawing ----
function screen(tone,mark,zh,en,html){
  $("screen").className=tone;
  $("mark").textContent=mark;
  $("title").innerHTML=esc(zh)+"<span class=\"en\">"+esc(en)+"</span>";
  $("body").innerHTML=html||"";
}
// done = how many steps are complete; at = "now" or "fail" for the next one.
function steps(done,at){
  $("steps").innerHTML=STEPS.map(function(s,i){
    var cls=i<done?"done":(i===done?at||"":"");
    var icon=cls==="done"?"✓":cls==="fail"?"✕":(i+1);
    return "<li class=\""+cls+"\"><i>"+icon+"</i><span>"+s[0]+"<span class=\"en\">"+s[1]+"</span></span></li>";
  }).join("");
}
function controls(mode){
  $("pick").hidden=mode!=="pick";
  $("again").hidden=mode!=="again";
  if(mode!=="busy")$("bar").hidden=true;
}
function showRunning(){
  if(!status){$("running").textContent="还没连上板子 Board not reached yet";return;}
  $("running").textContent="正在运行 Running: "+status.build+" · "+status.partition+
    (status.trial?" · 试用中 on trial":"");
}

// ---- talking to the board ----
function getJson(url){
  var ctl=new AbortController();
  var t=setTimeout(function(){ctl.abort();},T.request);
  return fetch(url,{cache:"no-store",signal:ctl.signal,credentials:"same-origin"}).then(function(r){
    if(!r.ok){var e=new Error("HTTP "+r.status);e.status=r.status;throw e;}
    return r.json();
  }).finally(function(){clearTimeout(t);});
}
function save(){
  try{
    if(job)localStorage.setItem(KEY,JSON.stringify(job));else localStorage.removeItem(KEY);
  }catch(e){}
}
function load(){
  try{
    var j=JSON.parse(localStorage.getItem(KEY));
    return j&&j.base&&Date.now()-j.started<30*60000?j:null;
  }catch(e){return null;}
}

// ---- idle: choose and check a file ----
function idle(){
  job=null;save();clearTimeout(timer);
  controls("pick");
  steps(file?1:0,file?"":"now");
  var note="";
  if(status&&status.rolled_back){
    note+=both("注意：上一次换上的固件没有通过试用，板子已换回旧版本。",
               "Note: the last new firmware failed its trial and the previous one was restored.");
  }
  if(status&&status.trial){
    screen("warn","!","当前固件还在试用期","Current firmware is still on trial",
      both("现在上传会覆盖掉唯一的备用版本，请等它确认完（运行满 30 秒）。",
           "Uploading now would overwrite your only fallback. Wait until it is confirmed."));
    timer=setTimeout(refresh,T.poll);
  }else if(!status){
    screen("","···","正在连接板子","Contacting the board",both.apply(null,rejoinText()));
    timer=setTimeout(refresh,T.poll);
  }else{
    screen("",">_","选择 firmware.bin","Choose firmware.bin",
      note+both("上传前不要拔电池。传输期间别在计算器上操作。",
                "Keep the batteries in. Leave the calculator alone during the upload."));
  }
  updateButton();
}
function refresh(){
  getJson("/status").then(function(s){status=s;showRunning();idle();},
                          function(){status=null;showRunning();idle();});
}
function updateButton(){
  var needAgree=!$("agreebox").hidden;
  $("go").disabled=!(file&&status&&!status.trial&&(!needAgree||$("agree").checked));
}
function fileProblem(zh,en){
  file=null;
  $("fileinfo").className="bad";
  $("fileinfo").innerHTML="<b>不能上传这个文件</b><span class=\"en\">This file cannot be uploaded</span>"+both(zh,en);
  steps(0,"fail");updateButton();
}
function checkFile(f){
  file=null;$("agreebox").hidden=true;$("agree").checked=false;
  $("fileinfo").className="";$("fileinfo").innerHTML="";
  if(!f){steps(0,"now");updateButton();return;}
  var max=(status&&status.max_size)||MAX_APP;
  var label=esc(f.name)+"（"+kb(f.size)+"）";
  if(!/\.bin$/i.test(f.name))return fileProblem(label+" 不是 .bin 文件。请选 .pio/build/xiao_esp32s3/firmware.bin。",
    "Not a .bin file. Choose firmware.bin from .pio/build/xiao_esp32s3.");
  if(f.size>max)return fileProblem(label+" 太大，板子最多放得下 "+kb(max)+"。",
    "Too large: the board holds at most "+kb(max)+".");
  if(f.size<MIN_APP)return fileProblem(label+" 太小，不是完整固件（bootloader.bin、partitions.bin 都不对）。",
    "Too small to be the firmware (bootloader.bin and partitions.bin are not it).");
  f.arrayBuffer().then(function(buf){
    var v=new DataView(buf);
    // ESP image magic, chip id 9 = ESP32-S3, app description magic word.
    if(v.getUint8(0)!==0xE9||v.getUint16(12,true)!==9||v.getUint32(32,true)!==0xABCD5432)
      return fileProblem(label+" 不是 ESP32-S3 的应用固件。请选 firmware.bin（不要选合并包）。",
        "Not an ESP32-S3 application image. Choose firmware.bin, not a merged image.");
    var m=/TI84FW-BUILD\[([A-Z][a-z]{2} [ \d]\d \d{4} \d\d:\d\d:\d\d)\]/.exec(new TextDecoder("latin1").decode(buf));
    file={name:f.name,size:f.size,build:m?m[1]:null,blob:f};
    var info="<b>✓ "+label+"</b>";
    if(!m){
      $("fileinfo").className="warn";$("agreebox").hidden=false;
      info+=both("认不出版本号。如果它不是本项目的固件，或是旧版本，换上后可能没有这个升级页面，甚至无法再无线升级。",
        "No version found. Other or old firmware may not have this page, or any way to update wirelessly.");
    }else if(status&&m[1]===status.build){
      $("fileinfo").className="warn";$("agreebox").hidden=false;
      info+=both("版本 "+esc(m[1])+"：板子现在运行的就是这一份。",
        "Version "+esc(m[1])+" is what the board is already running.");
    }else{
      info+=both("版本 "+esc(m[1]),"Version "+esc(m[1]));
    }
    $("fileinfo").innerHTML=info;
    steps(1,"");updateButton();
  },function(){fileProblem("读不出这个文件，请重新选择。","Could not read the file. Choose it again.");});
}

// ---- upload ----
function start(){
  if(!file||$("go").disabled)return;
  clearTimeout(timer);W=null;
  controls("busy");
  steps(1,"now");
  screen("","↑","准备上传","Getting ready",both("正在检查登录。","Checking your sign-in."));
  getJson("/update/check").then(function(s){
    status=s;showRunning();
    if(s.trial){idle();return;}
    upload(s);
  },function(e){
    if(e.status===401)fail("login");else fail("unreachable");
  });
}
function upload(base){
  job={base:base,expect:file.build,started:Date.now(),accepted:false,sent:false,seenNew:false};
  save();
  var form=new FormData();
  form.append("firmware",file.blob,file.name);
  var last=Date.now(), over=false;
  xhr=new XMLHttpRequest();
  function end(fn){if(over)return;over=true;clearInterval(watchdog);fn();}
  function lost(){end(function(){wait();});}  // outcome unknown: ask the board
  $("bar").hidden=false;$("prog").value=0;$("pct").textContent="0%";
  screen("","↑","正在上传","Uploading",both("保持这一页打开，不要断电。","Keep this page open and the power on."));
  xhr.upload.onprogress=function(e){
    if(!e.lengthComputable)return;
    last=Date.now();
    var p=Math.floor(e.loaded/e.total*100);
    $("prog").value=p;$("pct").textContent=p+"% · "+kb(e.loaded)+" / "+kb(e.total);
    if(e.loaded>=e.total)written();
  };
  xhr.upload.onload=written;
  function written(){
    if(job.sent)return;
    job.sent=true;save();last=Date.now();
    steps(2,"now");
    screen("","···","正在写入和校验","Writing and checking",
      both("文件传完了，还不算成功。","The file is sent. This is not success yet."));
  }
  xhr.onload=function(){end(function(){
    var text=xhr.responseText||"";
    if(xhr.status===401)return fail("login");
    if(xhr.status===200&&/Update Success/i.test(text)){job.accepted=true;save();return wait();}
    var m=/Update error:\s*([\s\S]*)/i.exec(text);
    fail("write",m?m[1].trim():"HTTP "+xhr.status+" "+text.slice(0,120));
  });};
  xhr.onerror=lost;xhr.onabort=lost;
  watchdog=setInterval(function(){
    if(Date.now()-last>(job.sent?T.reply:T.stall))xhr.abort();
  },1000);
  xhr.open("POST","/update");
  xhr.send(form);
}

// ---- after the upload: only /status decides ----
var W; // bookkeeping for the current wait
function wait(){
  controls("busy");$("bar").hidden=true;
  W={since:Date.now(),seen:Date.now(),sameBoot:0};
  showWaiting();
  timer=setTimeout(poll,T.poll);
}
function backLimit(){return job.base.auto_connect?T.backAuto:T.backManual;}
function showWaiting(){
  var quiet=Date.now()-W.seen;
  if(job.seenNew){
    steps(6,"now");
    screen("warn","!","连接断了，还没确认","Connection lost before confirmation",
      both.apply(null,rejoinText())+both("先不要断电。","Do not remove power yet."));
    return;
  }
  if(!job.accepted&&!job.sent){
    steps(1,"fail");
    screen("warn","?","连接断了，正在查结果","Connection dropped, checking the board",
      (quiet>T.hint?both.apply(null,rejoinText()):both("还不知道成功没有，别断电。","Outcome unknown. Keep the power on.")));
    return;
  }
  steps(quiet>T.hint?4:3,"now");
  var unsure=!job.accepted; // the whole file left, but the board's reply never came
  var h=hotspot()||"Wi-Fi";
  var list=job.base.auto_connect?"":
    "<ol><li>在计算器上运行 <b>prgmTIAI</b><span class=\"en\">Run prgmTIAI on the calculator</span></li>"+
    "<li>选 <b>SETTINGS &gt; CONNECT</b>，热点才会回来<span class=\"en\">Choose SETTINGS &gt; CONNECT to bring the hotspot back</span></li>"+
    "<li>手机重新连 <b>"+h+"</b>，回到这一页<span class=\"en\">Rejoin "+h+" and return to this page</span></li></ol>";
  screen(unsure?"warn":"",unsure?"?":"↻",
    unsure?"连接断了，结果还不确定":"板子正在重启，还不算成功",
    unsure?"Connection dropped, outcome unknown":"Restarting, not confirmed yet",
    (list||both.apply(null,rejoinText()))+
    "<p>已等待 Waiting "+Math.round((Date.now()-W.since)/1000)+" s</p>");
}
function poll(){
  clearTimeout(timer);
  var mine=job;
  if(!mine||!W||asking)return;  // never two polling loops at once
  asking=true;
  getJson("/status").then(function(s){
    asking=false;
    if(job!==mine)return;
    W.seen=Date.now();status=s;showRunning();judge(s);
  },function(){
    asking=false;
    if(job!==mine)return;
    timer=setTimeout(poll,T.poll);  // keep looking, even after a timeout
    var quiet=Date.now()-W.seen;
    var limit=backLimit();
    if(Date.now()-(job.seenNew?W.seen:W.since)>limit)fail(job.accepted?"noreturn":"unknown");
    else if(!job.seenNew||quiet>T.hint)showWaiting();
  });
}
// Decides from one /status answer what really happened.
function judge(s){
  var base=job.base;
  var rebooted=s.boot_id===undefined||s.boot_id!==base.boot_id;
  if(!rebooted){
    if(!job.accepted)return fail("interrupted");
    if(++W.sameBoot>=5)return fail("noreboot");
    showWaiting();timer=setTimeout(poll,T.poll);return;
  }
  if(s.partition===base.partition){
    return fail(job.accepted||job.seenNew||(job.sent&&s.rolled_back)?"rollback":"interrupted");
  }
  if(job.expect&&s.build!==job.expect)return fail("unexpected",s.build);
  if(s.build===base.build)return finish("same",s);
  if(s.trial===undefined)return finish("notrial",s);
  if(s.trial===false)return finish("ok",s);
  job.seenNew=true;save();
  var left=Math.max(0,Math.ceil((s.confirm_ms-s.uptime_ms)/1000));
  controls("busy");steps(6,"now");
  screen("warn","···","新固件已启动，试用中","New firmware is running, on trial",
    both(left?"还要约 "+left+" 秒。<b>现在断电或重启会退回旧版本。</b>":"马上确认。<b>先不要断电。</b>",
         left?"About "+left+" s left. Removing power now brings the old firmware back.":"Confirming. Keep the power on."));
  timer=setTimeout(poll,T.poll);
}

function versions(s){
  return "<p>旧 Old: "+esc(job.base.build)+" ("+esc(job.base.partition)+")<br>新 New: <b>"+esc(s.build)+"</b> ("+esc(s.partition)+")</p>";
}
function finish(kind,s){
  clearTimeout(timer);
  controls("again");
  if(kind==="ok"){
    steps(7);
    screen("ok","✓","升级成功","Update succeeded",
      versions(s)+both("新固件已通过试用并确认，可以断电了。","The new firmware is confirmed. Safe to power off."));
  }else if(kind==="same"){
    steps(6,"");
    screen("warn","=","板子重启了，但版本没变","Restarted, but the version did not change",
      versions(s)+both("你上传的和原来运行的是同一份固件，功能不会有变化。如果想换新版本，请重新编译再传。",
        "You uploaded the firmware it was already running. Rebuild and upload again for a new version."));
  }else{
    steps(6,"now");
    screen("warn","!","新版本已启动，但它不报告试用状态","New version running; it cannot report its trial",
      versions(s)+both("这是较旧的固件。保持通电至少 1 分钟，并在计算器上打开 prgmTIAI。",
        "This is older firmware. Keep it powered for a minute and open prgmTIAI on the calculator."));
  }
  job=null;save();
}

function fail(kind,detail){
  clearTimeout(timer);
  var keepLooking=kind==="noreturn"||kind==="unknown";
  controls("again");
  var safe=both("板子仍在运行原来的固件，可以直接重试。","The board still runs the old firmware. You can try again.");
  if(kind==="login"){
    steps(1,"fail");
    screen("bad","✕","失败：登录没通过","Failed: sign-in rejected",
      both("固件没有上传。点“重新开始”后再传，弹出登录框时输入 include/ota_secret.h 里的用户名和密码。",
           "Nothing was uploaded. Start over and enter the login from include/ota_secret.h.")+safe);
  }else if(kind==="unreachable"){
    steps(1,"fail");
    screen("bad","✕","失败：连不上板子，没有上传","Failed: board not reachable, nothing uploaded",both.apply(null,rejoinText()));
  }else if(kind==="write"){
    steps(2,"fail");
    screen("bad","✕","失败：板子没能写入固件","Failed: the board could not write it",
      "<p>板子给出的原因 Board says:<br><b>"+esc(detail||"?")+"</b></p>"+safe+
      both("检查文件是不是刚编译出的 firmware.bin，再试一次。","Check the file is a freshly built firmware.bin, then retry."));
  }else if(kind==="interrupted"){
    steps(1,"fail");
    screen("bad","✕","失败：上传中断","Failed: upload interrupted",
      safe+both("让手机靠近计算器，别锁屏、别切换 Wi-Fi。","Stay close, keep the screen on and do not switch Wi-Fi."));
  }else if(kind==="rollback"){
    steps(5,"fail");
    screen("bad","✕","失败：已退回旧固件","Failed: rolled back to the old firmware",
      both("新固件没有通过试用（启动后崩溃、重启或断电），板子换回了原来的版本。先找出新固件的问题再传。",
           "The new firmware restarted before it was confirmed, so the previous one is back. Fix it before retrying.")+
      "<p>现在运行 Running: "+esc(job.base.build)+"</p>");
  }else if(kind==="noreboot"){
    steps(3,"fail");
    screen("bad","✕","失败：板子没有重启","Failed: the board never restarted",safe);
  }else if(kind==="unexpected"){
    steps(5,"fail");
    screen("bad","✕","失败：运行的版本和上传的不一致","Failed: running version does not match the file",
      "<p>文件 File: "+esc(job.expect)+"<br>板子 Board: "+esc(detail)+"</p>");
  }else{
    steps(job&&job.accepted?4:1,"fail");
    screen("bad","✕",kind==="noreturn"?"超时：板子没有回来":"连接断了，结果未知",
      kind==="noreturn"?"Timed out: the board has not come back":"Connection lost, outcome unknown",
      "<ol><li>"+rejoinText()[0]+"<span class=\"en\">"+rejoinText()[1]+"</span></li>"+
      "<li>在计算器上运行 prgmTIAI，选 SETTINGS &gt; CONNECT。<span class=\"en\">On the calculator: prgmTIAI, SETTINGS &gt; CONNECT.</span></li>"+
      "<li>计算器也没反应时，卸一节电池断电再装回：没确认过的新固件会自动退回旧版本。<span class=\"en\">If the calculator gets no answer, pull a battery and put it back: unconfirmed firmware rolls back.</span></li></ol>"+
      both("这一页还在继续查找，板子一回来就会更新结果。","This page keeps checking and will update when the board answers."));
  }
  if(keepLooking){timer=setTimeout(poll,T.poll);}
  else{job=null;save();}
}

$("file").addEventListener("change",function(){checkFile(this.files[0]);});
$("agree").addEventListener("change",updateButton);
$("go").addEventListener("click",start);
$("again").addEventListener("click",function(){
  $("file").value="";file=null;$("fileinfo").innerHTML="";$("fileinfo").className="";
  $("agreebox").hidden=true;job=null;save();status=null;refresh();
});
window.addEventListener("beforeunload",function(e){
  if(job&&!job.sent){e.preventDefault();e.returnValue="";}
});
// Phones pause timers in the background: look again as soon as the user returns.
document.addEventListener("visibilitychange",function(){if(!document.hidden)poll();});

var resumed=load();
if(resumed){
  job=resumed;controls("busy");wait();
  getJson("/status").then(function(s){status=s;showRunning();},function(){});
}else{
  steps(0,"now");refresh();
}
})();
</script>
</body>
</html>)HTML";

}  // namespace UpdatePage
