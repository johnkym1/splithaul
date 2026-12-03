#pragma once
#include "win_text.h"
#include <vector>
#include <set>

namespace ats {
// Display text only. Never use this value as a city/company/cargo identifier.
inline std::string readableLabel(const std::string& source) {
    const auto original=winText::toWide(source,0);std::wstring text;
    bool space=false;
    for(const auto ch:original) {
        if(ch==L'_'||ch==L' '||ch==L'\t'||ch==L'\r'||ch==L'\n'||ch==0x00a0){space=!text.empty();continue;}
        if(space){text+=L' ';space=false;}text+=ch;
    }
    const std::set<std::wstring> smallWords={L"and",L"at",L"by",L"for",L"from",L"in",L"of",L"on",L"the",L"to",L"with"};
    const auto separator=[](wchar_t c){return c==L' '||c==L'('||c==L')'||c==L'/'||c==L'-';};
    for(size_t start=0;start<text.size();) {
        if(separator(text[start])){++start;continue;}
        size_t end=start+1;while(end<text.size()&&!separator(text[end]))++end;
        const auto word=text.substr(start,end-start);std::vector<WORD> types(word.size());
        if(GetStringTypeW(CT_CTYPE1,word.data(),winText::length(word.size()),types.data())) {
            bool hasUpper=false;for(auto type:types)hasUpper=hasUpper||(type&C1_UPPER)!=0;
            if(!hasUpper&&(types[0]&C1_LOWER)&&(start==0||!smallWords.count(word))) {
                wchar_t capital=word[0];
                if(LCMapStringEx(LOCALE_NAME_USER_DEFAULT,LCMAP_UPPERCASE,word.data(),1,&capital,1,nullptr,nullptr,0)==1)text[start]=capital;
            }
        }
        start=end;
    }
    return winText::toUtf8(text);
}
}
