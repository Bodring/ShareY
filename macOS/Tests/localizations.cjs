// Cross-platform check for the simple UTF-8 key/value tables used by ShareY.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const read = file => fs.readFileSync(path.join(__dirname,"..",file),"utf8");
let keys;
for(const locale of ["ru","en","de","es","fr","zh-Hans"]){
    const table = new Map();
    for(const line of read("Resources/"+locale+".lproj/Localizable.strings").trim().split(/\r?\n/)){
        const match = /^("(?:[^"\\]|\\.)*") = ("(?:[^"\\]|\\.)*");$/.exec(line);
        assert.ok(match,line);
        const key=JSON.parse(match[1]),value=JSON.parse(match[2]);
        assert.ok(key.trim() && value.trim() && !table.has(key),key);
        if(locale==="ru")assert.equal(key,value);
        else assert.doesNotMatch(value,/[А-Яа-яЁё]/u);
        table.set(key,value);
    }
    keys ??= [...table.keys()].sort();
    assert.deepEqual([...table.keys()].sort(),keys);
    const sections=read("Sources/ControlWindow.swift").split("var title:")[0];
    for(const item of sections.matchAll(/= "([^"]+)"/g))assert.ok(table.has(item[1]),item[1]);
    for(const state of read("Sources/ControlWindow.swift").matchAll(/state\.status = "([^"]+)"/g))
        assert.ok(table.has(state[1]),state[1]);
    for(const file of ["Appearance","SettingsView","WorkspaceView","SourceRender","Delivery","ShareY"]){
        const code=read("Sources/"+file+".swift");
        for(const m of code.matchAll(/(?:uiString|Text|Toggle|Button|Section|Picker|Menu|DisclosureGroup|Link|help|add)\("([^"\\\n]*[А-Яа-я][^"\\\n]*)"/gu)){
            assert.ok(table.has(m[1]),file+" "+m[1]);
        }
    }
    console.log(locale,table.size);
}
