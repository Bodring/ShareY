#pragma once
enum {
    OC_FLAT, OC_NONE, OC_CHARACTERS, OC_WORDS
};
static LPCWSTR ocrInfo(unsigned lang,int id){
    static const LPCWSTR labels[][6]={
        {L"В одну строку", L"Single line", L"Einzeilig", L"Una línea", L"Une seule ligne", L"单行"},
        {L"Текст не найден", L"No text found", L"Kein Text gefunden", L"No se encontró texto", L"Aucun texte trouvé", L"未找到文字"},
        {L"симв.", L"chars", L"Zeichen", L"car.", L"car.", L"字符"},
        {L"сл.", L"words", L"Wörter", L"pal.", L"mots", L"词"}
    };
    return labels[id][lang<6?lang:1];
}
