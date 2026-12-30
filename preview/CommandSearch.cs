using System;
using System.Collections.Generic;
using System.Linq;
using System.IO;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // A search target is a page ID and a focusable control ID, never a
    // coordinate, translated string, native command or executable.
    private static class CatalogTerms {
        internal static readonly (string title,string page,string target,string aliases)[] Settings={
            ("Боковая панель","look","edit-sidebar","меню порядок скрыть видимость плотность sidebar rail персонализация"),
            ("При наведении в окне","settings","mouse-hints","подсказки hover F1"),
            ("При выделении области","settings","capture-hints","подсказки рамка"),
            ("Язык","settings","lang","language sprache idioma langue 语言"),
            ("Автозапуск","settings","startup","при входе windows трей запуск startup"),
            ("Импорт общих настроек","settings","ini-import","перенос INI import"),
            ("Экспорт общих настроек","settings","ini-export","перенос INI export"),
            ("Диагностика","settings","diagnostics","память озу скорость время RAM memory"),
            ("Цветовая тема","look","day-0","цветовая схема theme оформление режим как в системе палитры цвета presets colors Linear Nord Catppuccin Everforest Terracotta Dracula"),
            ("Создать тему","look","new-theme","мои темы свои цвета сохранить тему palette create save"),
            ("Акцент","look","auto-accent","цвет интерфейса accent"),
            ("Масштаб интерфейса","look","scale","zoom dpi размер окна Alt+0"),
            ("Значки","look","packs","иконки пак иконок icon pack"),
            ("Заголовок окна","look","title","название логотип title"),
            ("Подсветка области","look","area-tone","акцент рамка hover"),
            ("Перенос оформления","look","themes-files","импорт экспорт темы INI"),
            ("Своя палитра","look","custom-colors","HEX RGB contrast"),
            ("Общие цвета","look","linked","day night связать день и ночь"),
            ("Вернуть цвета темы","look","colors-reset","reset colors"),
            ("Размеры и линии","look","interface-size","текст отступы контур интерфейса насыщенность толщина радиус UI sliders"),
            ("Шрифт","look","font","начертание заголовки TTF OTF font"),
            ("Панель захвата","region","Compact","компактная toolbar"),
            ("Инструменты разметки","region","markup-order","редактор кисть ластик порядок панель стрелка"),
            ("Умный ластик","region","markup-order","smart eraser"),
            ("Умные направляющие","region","markup-guides","выравнивание guides"),
            ("Пропорции области","region","FrameRatio","16:9 4:3 1:1 9:16 геометрия соотношение свободное выделение"),
            ("Затемнение вокруг рамки","region","RegionDim","яркость dim"),
            ("Курсор в кадре","region","Cursor","мышь указатель cursor"),
            ("После выделения","region","FinishOnRelease","быстрый снимок разметка действие"),
            ("С пробелом","region","SpaceText","пробел при отпускании мыши OCR"),
            ("Увеличение","region","LoupeZoom","magnifier"),
            ("Сдвигать панель за границы выделения","region","AutoMoveToolbar","toolbar"),
            ("Масштаб как в основном окне","region","Toolbar","toolbar scale"),
            ("Время ожидания","region","WarmSeconds","warm delay"),
            ("Лупа","region","Magnifier","увеличение zoom magnifier"),
            ("Пиксельная сетка","region","LoupeGrid","сетка pixel grid"),
            ("Определять окна под курсором","region","Detect","автоопределение окно alt"),
            ("Тень окна","region","Shadow","shadow"),
            ("Кнопки подтверждения","region","FrameButtons","ок отмена рамки"),
            ("Масштаб панели","region","ToolbarLinked","размер значков"),
            ("Подготовка захвата","region","KeepWarm","ускорение память прогрев warm"),
            ("Миниатюра после захвата","after","ShowPreview","уведомление плавающая карточка thumbnail"),
            ("Угол экрана","after","corner-0","ширина миниатюры расположение preview"),
            ("Показать пример","after","sample","F6"),
            ("Ширина миниатюры","after","PreviewWidth","preview width"),
            ("Скрывать через","after","PreviewSeconds","preview time"),
            ("Действия при наведении","after","PreviewCompact","hover"),
            ("Очистить через","after","ClipboardSeconds","clipboard timer"),
            ("Двойной щелчок","after","PreviewDoubleClick","миниатюра"),
            ("Автоочистка буфера","after","ClearClipboard","время очистить clipboard"),
            ("Звук затвора","after","CaptureSound","щелчок звук sound shutter"),
            ("Звук завершения","after","ActionSound","звук sound"),
            ("Качество JPEG","format","Quality","качество вес файла размер файла jpg сжатие фото quality"),
            ("Сжатие PNG","format","Compression","вес файла размер файла compression"),
            ("JPEG, если PNG больше","format","Threshold","threshold"),
            ("Фильтр увеличения","format","filter","filter"),
            ("Увеличивать окна и мониторы","format","scale-all","scale"),
            ("Масштаб результата","format","ExportScale","увеличение фильтр пиксели dpi"),
            ("Сохранение","after","dest","файл и буфер сохранить папка"),
            ("Папка снимков","files","choose","каталог куда сохранять путь"),
            ("Название приложения, если известно","files","FileNoApp","application"),
            ("Случайные буквы и цифры","files","FileRandom","random"),
            ("Время","files","FileTime","time"),
            ("Подпапка","files","FileDir","структура папок год месяц день"),
            ("Имя файла","files","FileDate","дата время шаблон случайные буквы filename"),
            ("Разделитель","files","FileJoin","название файла имя файла точка дефис"),
            ("История","files","ShowRecent","недавние файлы сканирование отключить галерею"),
            ("Автоочистка снимков","files","ExpireDays","срок хранения корзина удаление retention automatic cleanup"),
            ("Подключить папку","gallery","gallery-more","источники архив"),
            ("Искать внутри снимков","gallery","gallery-more","поиск OCR текст на снимках"),
            ("Коррекция HDR","colors","hdr-state-0","SDR монитор цвет"),
            ("Мониторы","colors","screens","дисплеи HDR исключения"),
            ("Формат цвета","colors","PickerFormat","HEX RGB HSL пипетка"),
            ("Состояние монитора","colors","screens","HDR SDR"),
            ("Последние цвета","colors","keep-colors","история пипетки swatches"),
            ("Микрофон","video","RecordMicrophone","запись голоса звук microphone"),
            ("Системный звук","video","RecordSound","аудио звук audio"),
            ("Частота кадров","video","MP4Fps","fps видео"),
            ("Максимальная ширина","video","MP4Width","MP4 width"),
            ("Кодек","video","UseHEVC","HEVC H.264 H.265"),
            ("Сжатие видео","video","MP4Crf","CRF"),
            ("Частота кадров GIF","video","GIFFps","GIF fps"),
            ("Ширина GIF","video","GIFWidth","GIF width"),
            ("Палитра GIF","video","GIFColors","GIF"),
            ("Начало записи","video","RecordDelay","recording delay"),
            ("Показывать рамку","video","RecordBorder","border"),
            ("Битрейт","video","Bitrate","качество записи bitrate"),
            ("Подсветка кликов","video","ClickRings","мышь clicks"),
            ("Папка программы","about","program","portable версия exe"),
            ("Лицензии","about","licenses","авторы компоненты лицензия"),
            ("Клавиатура","binds","Keys","сочетания клавиш горячие клавиши привязки shortcuts")
        };
    }
    private string pendingSetting;
    private void RestoreSearchFocus(){
        string item=pendingSetting;
        if(item==null)return;
        if(page=="look"&&(lookPending||lookSaving||look==null)||page=="region"&&barPending)return;
        pendingSetting=null;
        if(ready&&draft.Length==0&&(page=="look"||page=="region"))FocusSetting(page,item);
    }
    private void RevealSetting(string destinationPage,string control){
        if(destinationPage=="binds")keyTab=0;
        if(destinationPage=="video"){
            movieGif=control.StartsWith("GIF",StringComparison.Ordinal);
            if(movieGif||control.StartsWith("MP4",StringComparison.Ordinal)||control=="Bitrate"||control=="UseHEVC")QualityExpanded=true;
        }
        if(control=="diagnostics")diagnosticOpen=true;
        if(control=="startup")startupDetails=true;
        Navigate(destinationPage);
        if(page!=destinationPage||!ready)return;
        if(control=="ExpireDays"&&!historyEnabled){
            control="ShowRecent";
            Notice(T("Для автоочистки включите историю."));
        }
        if(control=="ExportScale"||control=="scale-all"||control=="filter")scaleExpanded=true;
        if(destinationPage=="region"&&barPending&&control.StartsWith("markup-",StringComparison.Ordinal)){
            pendingSetting=control;return;
        }
        if(destinationPage=="look"){
            if(look==null||lookPending){pendingSetting=control;return;}
            if(look.preview)ToggleDemo();
        }
        FocusSetting(destinationPage,control);
    }
    private void FocusSetting(string destinationPage,string control){
        if(destinationPage=="region"&&(control.StartsWith("markup-",StringComparison.Ordinal)||
            control=="FrameRatio"||control=="AutoMoveToolbar"||control=="Compact"||control=="Shadow"||
            control=="Toolbar"||control=="ToolbarLinked"||control=="FrameButtons"||control=="KeepWarm"||
            control=="WarmSeconds"))regionAdvanced=true;
        Refresh();
        var target=spots.FirstOrDefault(s=>s.id==control&&s.enabled);
        if(target==null){
            string parent=destinationPage=="after"?
                (control=="ClearClipboard"||control=="ClipboardSeconds"?(Value("Copy")==0?"dest":"ClearClipboard"):"ShowPreview"):
                control=="screens"?"update-monitors":control=="LoupeGrid"||control=="LoupeZoom"?"Magnifier":control=="SpaceText"?"FinishOnRelease":
                control=="WarmSeconds"?"KeepWarm":control=="Shadow"?"Detect":control=="Toolbar"?"ToolbarLinked":
                control=="filter"||control=="scale-all"?"ExportScale":control=="Threshold"?"codec-0":control=="MP4Crf"?"Bitrate":
                control=="Quality"?"codec-2":control=="Compression"?"codec-1":control=="startup"?"launch-info":null;
            if(parent==null)return;
            target=spots.FirstOrDefault(s=>s.id==parent);
        }
        if(target==null)return;
        int position=scroll+target.r.Top-content.Top-72;
        FocusSpot(target);
        if(target.body)ScrollTo(position);
        Invalidate();
    }
    private void SearchImageTools(string q,List<(string name,string icon,Action action)> entries){
        bool Match(string text)=>text.IndexOf(q,StringComparison.CurrentCultureIgnoreCase)>=0;
        void Add(string label,string icon,Action<MediaFile> go){
            if(!Match(label)&&!Match(T(label)))return;
            MediaFile file=page=="gallery"?(selectedFiles.Count==1?catalog.Find(selectedFiles.First()):null):memoryImage??latest;
            if(file?.Type!=null)file=null;
            string hint=file==null?T("Галерея"):Path.GetFileName(file.Path);
            entries.Add((T(label)+"  ·  "+hint,icon,()=>{
                if(file!=null)go(file);
                else{Navigate("gallery");Notice(T("Сначала выберите один снимок."));}
            }));
        }
        Add("Линейка на снимке","tool-magnify",file=>Edit(file,false,ImageTool.Measure));
        Add("Считать QR-код","qr",file=>Codes(file));
        Add("Найти личные данные","tool-text",file=>Edit(file,false,ImageTool.Redact));
    }
    private void SearchMode(int mode){
        if(lookPending||lookSaving){Notice(T("Настройки сейчас заняты. Повторите позже."));return;}
        if(page=="look"){
            if(look==null)return;
            SetBefore(false);ChangeLook("Mode",mode);
        }else if(Value("Mode")!=mode)Apply(("Mode",mode));
    }
    private void SearchSettings(string q,List<(string name,string icon,Action action)> entries){
        bool Match(string text)=>text.IndexOf(q,StringComparison.CurrentCultureIgnoreCase)>=0;
        foreach(var field in CatalogTerms.Settings){
            if(!Match(T(field.title))&&!Match(field.title)&&!Match(field.aliases)&&!Match(T(field.aliases))&&
                !(field.target=="ExpireDays"&&Match(T("Срок хранения")))&&
                !(field.target=="lang"&&languages.Any(Match)))continue;
            string name=T(field.title)+"    ·    "+NavCaption(field.page);
            entries.Add((name,"settings",()=>RevealSetting(field.page,field.target)));
        }
        string simple=q.Replace(" ","");
        if(simple.Length==0)return;
        for(int i=0;i<keyActions.Length;i++){
            var k=keyActions[i];var combo=KeyLabel(k.key);
            string alias=combo.Replace("PrtScr","PrintScreen");
            bool visible=combo.Replace(" ","").IndexOf(simple,StringComparison.OrdinalIgnoreCase)>=0||
                alias.Replace(" ","").IndexOf(simple,StringComparison.OrdinalIgnoreCase)>=0;
            if(!visible||Value(k.key)==0)continue;
            int index=i;
            string status=Value("Keys")==0?T("Выключено"):(conflicts&(1<<i))!=0?T("Сочетание занято другой программой"):T("Включено");
            entries.Add((T(k.name)+"     "+combo+" · "+status,"shortcuts",()=>RevealSetting("binds","binding-"+index)));
        }
    }
    // Do not rescan large file lists on hover and partial repaints.
    private List<MediaFile> resultSource;
    private string resultQuery;
    private MediaFile[] matchingFiles;
    private void ForgetResults(){resultSource=null;resultQuery=null;matchingFiles=null;}
    private MediaFile[] SearchNames(string q){
        if(resultSource!=files||q!=resultQuery||matchingFiles==null){
            resultSource=files;resultQuery=q;
            matchingFiles=files.Where(f=>GalleryLayout.MatchesName(f,q)).Take(60).ToArray();
        }
        return matchingFiles;
    }
 }
}
