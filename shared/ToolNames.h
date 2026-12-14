#pragma once
#include "Tools.h"

// The language order follows languageTags in Windows and the Mac bundle.
// The tool numbers and project IDs come from Tools.h and never change with locale.
enum { SY_TOOL_LANGUAGES=6 };
static inline const wchar_t *syToolTitle(int id,unsigned language){
    static const wchar_t *const labels[][SY_TOOL_LANGUAGES]={
        {L"Выделение области",L"Region",L"Rechteckiger Bereich",L"Área rectangular",L"Zone rectangulaire",L"矩形选区"},
        {L"Овальная область",L"Ellipse region",L"Elliptischer Bereich",L"Área elíptica",L"Zone elliptique",L"椭圆选区"},
        {L"Произвольная область",L"Freehand region",L"Freihandbereich",L"Área libre",L"Zone libre",L"自由选区"},
        {L"Выбор объекта",L"Select",L"Auswählen",L"Seleccionar",L"Sélection",L"选择"},
        {L"Прямоугольник",L"Rectangle",L"Rechteck",L"Rectángulo",L"Rectangle",L"矩形"},
        {L"Эллипс",L"Ellipse",L"Ellipse",L"Elipse",L"Ellipse",L"椭圆"},
        {L"Линия",L"Line",L"Linie",L"Línea",L"Ligne",L"线条"},
        {L"Стрелка",L"Arrow",L"Pfeil",L"Flecha",L"Flèche",L"箭头"},
        {L"Карандаш",L"Pencil",L"Stift",L"Lápiz",L"Crayon",L"画笔"},
        {L"Текст",L"Text",L"Text",L"Texto",L"Texte",L"文字"},
        {L"Текст на плашке",L"Speech balloon",L"Sprechblase",L"Bocadillo",L"Bulle de texte",L"气泡"},
        {L"Нумерация",L"Step",L"Nummerierung",L"Numeración",L"Numérotation",L"编号"},
        {L"Изображение",L"Image",L"Bild",L"Imagen",L"Image",L"图像"},
        {L"Штамп",L"Clone",L"Stempel",L"Clonar",L"Tampon",L"仿制图章"},
        {L"Эмодзи",L"Emoji",L"Emoji",L"Emoji",L"Émoji",L"表情"},
        {L"Курсор",L"Cursor",L"Mauszeiger",L"Cursor",L"Curseur",L"光标"},
        {L"Маркер",L"Highlight",L"Textmarker",L"Marcador",L"Surligneur",L"荧光笔"},
        {L"Умный ластик",L"Smart eraser",L"Intelligenter Radierer",L"Borrador inteligente",L"Gomme intelligente",L"智能橡皮擦"},
        {L"Размытие",L"Blur",L"Weichzeichnen",L"Desenfocar",L"Flou",L"模糊"},
        {L"Пикселизация",L"Pixelate",L"Verpixeln",L"Pixelar",L"Pixellisation",L"马赛克"},
        {L"Лупа",L"Magnify",L"Lupe",L"Lupa",L"Loupe",L"放大镜"},
        {L"Подсветка",L"Spotlight",L"Spotlicht",L"Foco",L"Projecteur",L"聚光灯"},
    };
    _Static_assert(sizeof(labels)/sizeof(*labels)==LB_TOOLS,"Missing localized tool");
    if(id<1||id>LB_TOOLS)return L"";
    return labels[id-1][language<SY_TOOL_LANGUAGES?language:0];
}
