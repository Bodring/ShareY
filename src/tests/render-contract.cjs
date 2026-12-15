// Run the shipped extension handlers without a browser or a native host.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

async function run(platform) {
    const event = {addListener(){}, removeListener(){}};
    const noop = async () => {};
    const api = {
        i18n:{getUILanguage:()=>"en"}, debugger:{onDetach:event},
        tabs:{onActivated:event,onUpdated:event,onDetached:event,onRemoved:event},
        action:{onClicked:event,setBadgeText:noop,setTitle:noop,setBadgeBackgroundColor:noop}
    };
    const script = fs.readFileSync(path.join(__dirname,"../../Browser",platform,"background.js"),"utf8");
    const ctx = vm.createContext({chrome:api,browser:api,clearTimeout,atob});
    vm.runInContext(script,ctx);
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
    console.log(platform,"14 valid crops, invalid requests, damaged image and cancellation passed");
}
(async()=>{for(const platform of ["Chromium","Firefox"])await run(platform);})();
