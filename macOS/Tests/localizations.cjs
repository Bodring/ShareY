// Cross-platform check for the simple UTF-8 key/value tables used by ShareY.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const read = file => fs.readFileSync(path.join(__dirname,"..",file),"utf8");
const locales=["ru","en","de","es","fr","zh-Hans"];
const common = [];
for(const file of ["SettingsWords","MarkMenu","AfterUI"]){
    const source=read("../src/"+file+".h");
    for(const match of source.matchAll(/\{L"[^"]*"(?:,\s*L"[^"]*"){5}\}/gu)){
        const words=Array.from(match[0].matchAll(/L"([^"]*)"/gu),m=>m[1].split("\\t")[0]);
        if(file==="SettingsWords"||["По левому краю","По правому краю","По верхнему краю","По нижнему краю",
            "По центру по горизонтали","По центру по вертикали","Равные интервалы по горизонтали",
            "Равные интервалы по вертикали","На передний план","На задний план","Заблокировать",
            "Слева внизу","Справа внизу","Слева вверху","Справа вверху","Расположение","Скрывать через",
            "Копировать стиль","Запомнить стиль инструмента","Ширина","Открепить","Сохранить как…","Закрыть"].includes(words[0]))
            common.push(words);
    }
}
assert.equal(common.length,30);
let keys;
for(const [index,locale] of locales.entries()){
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
    for(const row of common)assert.equal(table.get(row[0]),row[index],locale+" "+row[0]);
    keys ??= [...table.keys()].sort();
    assert.deepEqual([...table.keys()].sort(),keys);
    const sections=read("Sources/ControlWindow.swift").split("var title:")[0];
    for(const item of sections.matchAll(/= "([^"]+)"/g))assert.ok(table.has(item[1]),item[1]);
    for(const state of read("Sources/ControlWindow.swift").matchAll(/state\.status = "([^"]+)"/g))
        assert.ok(table.has(state[1]),state[1]);
    for(const file of ["Appearance","SettingsView","WorkspaceView","SourceRender","Delivery","ShareY","CommandSettings","LayerOrder","Hotkeys","ShotPreview","Markup","ShareIcons"]){
        const code=read("Sources/"+file+".swift");
        for(const m of code.matchAll(/(?:uiString|Text|Toggle|Button|Section|Picker|Menu|DisclosureGroup|Link|help|add)\("([^"\\\n]*[А-Яа-я][^"\\\n]*)"/gu)){
            assert.ok(table.has(m[1]),file+" "+m[1]);
        }
    }
    console.log(locale,table.size);
}
