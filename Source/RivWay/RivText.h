#pragma once
#include "CoreMinimal.h"

// Labels resolve on access so changing the language updates open menus,
// the map, and the live HUD without reloading the map or the player profile.
namespace RivText
{
void Use(int Language);
const TCHAR* Tr(const TCHAR* Source);
FString Format(const TCHAR* Pattern,...);
FString Upper(FString Value);
bool Validate();

template<int N>
struct FLabels
{
    const TCHAR* Keys[N];
    constexpr int Num() const { return N; }
    const TCHAR* operator[](int I) const { return Tr(Keys[I]); }
};
template<typename... T> constexpr auto Labels(T... Keys)
{
    return FLabels<sizeof...(T)>{{Keys...}};
}
}
#define RIV_TEXT(Source) RivText::Tr(TEXT(Source))
