// Run the shipped extension handlers without a browser or a native host.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

async function run(platform) {
    const root = path.join(__dirname,"../../Browser",platform);
    const manifest = JSON.parse(fs.readFileSync(path.join(root,"manifest.json"),"utf8"));
    assert.equal(manifest.default_locale, "en");
    assert.equal(manifest.description, "__MSG_description__");
    let english;
    for (const code of ["en","ru","de","es","fr","zh_CN"]) {
        const file = "_locales/" + code + "/messages.json";
        const strings = fs.readFileSync(path.join(root,file),"utf8");
        assert.equal(strings,fs.readFileSync(path.join(root,"..","Firefox",file),"utf8"));
        const locale = JSON.parse(strings);
        if (!english) english = locale;
        assert.deepEqual(Object.keys(locale).sort(),Object.keys(english).sort());
        assert.ok(locale.description.message.length <= 132);
        assert.ok(Object.values(locale).every(v => v.message.trim().length > 0));
    }
    const event = {addListener(){}, removeListener(){}};
    const noop = async () => {};
    const deadlines = new Set();
    const titles = [];
    let ports=0,attachments=0;
    const api = {
        i18n:{getMessage:key=>english[key].message},
        runtime:{connectNative(){ ports++; throw Error("unexpected host"); }},
        debugger:{onDetach:event,attach:async()=>{ attachments++; }},
        scripting:{executeScript:async()=>[{result:null}]},
        tabs:{onActivated:event,onUpdated:event,onDetached:event,onRemoved:event,
              get:async()=>({active:true,windowId:4}), getZoom:async()=>1},
        action:{onClicked:event,setBadgeText:noop,setTitle:async arg=>titles.push(arg.title),setBadgeBackgroundColor:noop}
    };
    const script = fs.readFileSync(path.join(root,"background.js"),"utf8");
    const ctx = vm.createContext({chrome:api,browser:api,atob,
        setTimeout(handler,ms){const timer={handler,ms};deadlines.add(timer);return timer;},
        clearTimeout(timer){deadlines.delete(timer);}
    });
    vm.runInContext(script,ctx);
    await ctx.start({active:true,id:7,windowId:4});
    await new Promise(resolve=>setImmediate(resolve));
    assert.equal(ports+attachments,0,"blocked pages never open the native host or debugger");
    assert.equal(titles.at(-1),"ShareY · "+english.error_page.message);
    assert.equal(deadlines.size,0);
    let closed=false;
    ctx.session={state:"preview",size:{width:320,height:200},port:{disconnect(){closed=true;}}};
    vm.runInContext("current = session",ctx);
    for(const percent of [100,150,200,300,400,600,800]) {
        for(const y of [0,139]) {
            const r={type:"render",x:10,y,w:101,h:61,percent,
                     width:Math.round(101*percent/100),height:Math.round(61*percent/100)};
            ctx.validRequest(ctx.session,r);
            for(const bad of [{type:"save"},{x:-1},{x:220},{y:140},{percent:99},{percent:801},
                              {width:r.width+1},{h:1.5},{height:null},{w:Infinity}])
                assert.throws(()=>ctx.validRequest(ctx.session,{...r,...bad}));
        }
    }
    assert.throws(()=>ctx.dimensions("invalid"));
    assert.throws(()=>ctx.validRequest(ctx.session,null));
    await ctx.reply(ctx.session,{type:"cancel"});
    assert.ok(closed && ctx.session.finished);

    // Fake time only. A stale response must not be reported as a successful save.
    const header=(w,h)=>{
        const buf=Buffer.alloc(36);
        Buffer.from("89504e470d0a1a0a0000000d49484452","hex").copy(buf);
        buf.writeUInt32BE(w,16);buf.writeUInt32BE(h,20);
        return buf.toString("base64");
    };
    api.scripting.executeScript=async()=>[{result:{dpr:1,pinch:1,width:320,height:200,x:0,y:0}}];
    api.debugger.sendCommand=async()=>({data:header(64,37)});
    api.tabs.captureVisibleTab=async()=>"data:image/png;base64,"+header(64,37);
    for(const saved of [false,true]){
        let posts=0,disconnects=0;
        const first=ctx.setTimeout(()=>assert.fail("old preview timer fired"),300000);
        ctx.session={id:7,windowId:4,state:"preview",timer:first,size:{width:320,height:200},
            surface:{dpr:1,pinch:1,width:320,height:200,x:0,y:0,zoom:1},
            port:{disconnect(){disconnects++;},postMessage(line){assert.equal(line,"render "+header(64,37));posts++;}}};
        vm.runInContext("current = session",ctx);
        await ctx.reply(ctx.session,{type:"render",x:2,y:1,w:64,h:37,width:64,height:37,percent:100});
        assert.equal(posts,1);
        assert.equal(ctx.session.state,"saving");
        assert.ok(!deadlines.has(first) && deadlines.size===1);
        const last=[...deadlines][0];
        assert.equal(last.ms,300000);
        if(saved) await ctx.reply(ctx.session,{type:"saved"});
        else last.handler();
        await new Promise(resolve=>setImmediate(resolve));
        assert.equal(vm.runInContext("current",ctx),null);
        assert.equal(deadlines.size,0);
        assert.equal(disconnects,1);
        assert.equal(titles.at(-1),saved?"ShareY Render · Alt+Shift+Y":"ShareY · "+english.error_unconfirmed.message);
        last.handler();
        assert.equal(disconnects,1);
    }
    if(platform==="Firefox"){
        // At 120% paint scale 15 CSS pixels can truncate to 26, not 27.
        const zoom=1.2,dpr=1.5,scale=dpr*zoom;
        api.tabs.captureVisibleTab=async(window,{rect})=>{
            assert.ok(Math.floor(rect.width*scale)>=27);
            return "data:image/png;base64,"+header(Math.floor(rect.width*scale),Math.floor(rect.height*scale));
        };
        ctx.trimEdges=async(data,x,y,w,h)=>header(w,h);
        const result=await ctx.render({surface:{dpr,zoom,x:0,y:0}},{x:0,y:0,width:27,height:27,percent:120});
        assert.equal(result,header(27,27));
    }
    console.log(platform,"six locales, 14 crops, invalid requests, cancellation, restricted tabs and save deadlines passed");
}
(async()=>{for(const platform of ["Chromium","Firefox"])await run(platform);})();
