#pragma once
// Every text of the interface is written in Russian in the code and looked up here in the chosen language:
// ru(L"Закрыть"). The row is found by the compiler, so a text without a translation does not build.
// Included by common.h.
enum Lang {Ru,Uk,De,En,Sk,Zh,LangCount};
#include "words.h"
inline constexpr const wchar_t* langCodes[]={L"ru",L"uk",L"de",L"en",L"sk",L"zh"};
inline constexpr const wchar_t* langNames[]={L"Русский",L"Українська",L"Deutsch",L"English (US)",L"Slovenčina",L"简体中文"};
inline constexpr Lang langOrder[]={Uk,Ru,De,En,Sk,Zh}; // as shown to the user
struct Text {
    int row=-1;
    template<size_t N> consteval Text(const wchar_t(&s)[N]){
        for(int i=0;i<int(size(words))&&row<0;i++){
            auto w=words[i][Ru];size_t n=0;
            while(w[n]&&w[n]==s[n])n++;
            if(w[n]==s[n])row=i;
        }
        if(row<0)throw "add this text to words.h";
    }
};
inline int langOf(const wchar_t* code){for(int i=0;i<LangCount;i++)if(!wcscmp(code,langCodes[i]))return i;return -1;}
// The language the user has chosen, or -1 before the first choice.
inline wstring languageFile(){
    wchar_t dir[MAX_PATH]{};return SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))?wstring(dir)+L"\\MacDesktop\\settings.ini":L"";
}
inline int chosenLanguage(const wstring& file=languageFile()){
    wchar_t code[8]{};GetPrivateProfileStringW(L"Dock",L"Language",L"",code,8,file.c_str());return langOf(code);
}
inline int systemLanguage(){
    switch(PRIMARYLANGID(GetUserDefaultUILanguage())){
    case LANG_RUSSIAN:return Ru;
    case LANG_UKRAINIAN:return Uk;
    case LANG_GERMAN:return De;
    case LANG_SLOVAK:return Sk;
    case LANG_CHINESE:return Zh;
    default:return En;
    }
}
// Tables of names are filled before main, so the language is read at the first use and
// a change of it needs a new start of the program.
inline int& language(){
#ifdef RUSSIAN_TEST
    static int now=Ru;
#else
    static int now=[]{
        if(auto p=wcsstr(GetCommandLineW(),L"/lang "))if(int l=langOf(wstring(p+6,2).c_str());l>=0)return l;
        int l=chosenLanguage();return l>=0?l:GetFileAttributesW(languageFile().c_str())!=INVALID_FILE_ATTRIBUTES?int(Ru):systemLanguage(); // before 1.2 there was only Russian
    }();
#endif
    return now;
}
inline const wchar_t* ru(Text t){return words[t.row][language()];}
inline const wchar_t* localeName(){
    static constexpr const wchar_t* names[]={L"ru-RU",L"uk-UA",L"de-DE",L"en-US",L"sk-SK",L"zh-CN"};return names[language()];
}
// A stored default name such as «Заметки» follows the language, a name the user gave does not.
inline wstring follow(const wstring& s,Text t){
    for(auto w:words[t.row])if(s==w)return ru(t);
    return s;
}
inline bool dotted(){return language()==En||language()==Zh;} // 1,234.5 instead of 1 234,5
inline const wchar_t* point(){return dotted()?L".":L",";}
// The filter of a file dialog: names and masks in pairs.
inline wstring fileKinds(initializer_list<const wchar_t*> parts){
    wstring s;for(auto p:parts){s+=p;s+=L'\0';}
    return s+L'\0';
}
