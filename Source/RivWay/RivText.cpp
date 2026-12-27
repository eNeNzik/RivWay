#include "RivText.h"
#include <cstdarg>

namespace RivText
{
namespace
{
struct FEntry { const TCHAR* Source; const TCHAR* English; const TCHAR* Russian; };
constexpr FEntry Dictionary[]={
#define LINE(UA,EN,RU) {TEXT(UA),TEXT(EN),TEXT(RU)},
#include "Messages.inl"
#undef LINE
};
thread_local int Current=0;

const FEntry* Find(const TCHAR* Source)
{
    int First=0,Last=UE_ARRAY_COUNT(Dictionary);
    while(First<Last)
    {
        const int Mid=(First+Last)/2;
        const int Cmp=FCString::Strcmp(Dictionary[Mid].Source,Source);
        if(!Cmp) return &Dictionary[Mid];
        if(Cmp<0) First=Mid+1;
        else Last=Mid;
    }
    return nullptr;
}
}
void Use(int Language) { Current=Language==1 || Language==2 ? Language : 0; }
const TCHAR* Tr(const TCHAR* Source)
{
    if(Current && Source && *Source)
        if(const auto* Match=Find(Source)) return Current==1 ? Match->English : Match->Russian;
    return Source;
}
FString Format(const TCHAR* Pattern,...)
{
    const TCHAR* Fmt=Tr(Pattern);
    TCHAR Result[512];
    va_list Args;
    va_start(Args,Pattern);
    const int Count=FCString::GetVarArgs(Result,UE_ARRAY_COUNT(Result),Fmt,Args);
    va_end(Args);
    return Count>=0 && Count<int(UE_ARRAY_COUNT(Result)) ? FString(Count,Result) : FString();
}
FString Upper(FString Value)
{
    for(TCHAR& C:Value)
    {
        if(C>=TEXT('а') && C<=TEXT('я')) C-=TEXT('а')-TEXT('А');
        else if(C==TEXT('ї')) C=TEXT('Ї');
        else if(C==TEXT('і')) C=TEXT('І');
        else if(C==TEXT('є')) C=TEXT('Є');
        else if(C==TEXT('ґ')) C=TEXT('Ґ');
        else if(C==TEXT('ё')) C=TEXT('Ё');
        else C=FChar::ToUpper(C);
    }
    return Value;
}
bool Validate()
{
    for(const auto& Entry:Dictionary)
        if(!*Entry.English || !*Entry.Russian || Find(Entry.Source)!=&Entry) return false;
    return Upper(TEXT("їхати, гальмо, съёмка"))==TEXT("ЇХАТИ, ГАЛЬМО, СЪЁМКА");
}
}
