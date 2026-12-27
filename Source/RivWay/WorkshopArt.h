#pragma once
#include "CoreMinimal.h"

namespace RivHUD::Art
{
// The larger illustrations are independent from the small simplified HUD
// glyphs. Shapes share a 320 x 132 coordinate space with 4 units of bleed.
inline FAnsiString Mirror(const char* Half)
{
    FAnsiString Pair(Half);
    Pair+="<g transform=\"translate(320 0) scale(-1 1)\">";
    Pair+=Half;
    Pair+="</g>";
    return Pair;
}

inline FAnsiString Chassis(bool Stripped)
{
    FAnsiString Body=R"svg(
<path fill="none" stroke="white" stroke-width="6" stroke-linejoin="round" d="M9 89L16 76L42 63L87 55Q133 26 171 26Q202 24 249 42L289 47L309 46L306 58L296 65L305 78L297 88L275 95Q275 55 244 53Q211 54 211 96H99Q100 54 66 54Q34 55 34 96H10Z"/>
<path d="M15 88L27 78L31 89Z M99 58L135 37L159 32L151 55Z M164 31L199 32L224 41L159 54Z M258 49L298 52L288 57L269 57Z"/>
<path d="M38 67L14 80M92 54L126 92M156 56L151 94M227 42L194 94M271 61L288 83L300 64M186 98L198 70" stroke="white" stroke-width="4" fill="none"/>)svg";
    if(Stripped)
    {
        Body+=R"svg(
<path d="M99 59L110 57L129 81L156 86L168 83L177 54L170 48L189 43L187 76L181 91H109Z M197 47L224 42L238 50Q213 52 207 77L189 85Z M262 45L307 38L310 44L280 53Z M39 66L19 76L33 76Z"/>
<path d="M108 65L118 77M191 54H206M190 62H205M188 71H201M275 69L288 73" stroke="black" stroke-width="4"/>
<path d="M77 57L107 55L105 64L89 63Z M215 44L263 46L260 51H214Z"/>)svg";
    }
    else
    {
        Body+=R"svg(
<path fill="none" stroke="white" stroke-width="3.4" d="M95 58L212 56L197 93H106L97 67Z M103 59L151 93M152 58L105 94M154 58L196 93M211 57L152 94M8 92H33M278 93L295 66M90 52L102 60L65 57"/>
<path d="M97 96H214V100H97Z M84 50L133 29L161 26L100 54Z M273 64H297L285 77Z"/>)svg";
    }
    constexpr const char* Wheel=R"svg(
<circle r="26.5" fill="black" stroke="white" stroke-width="4.5"/>
<circle r="20.5" fill="none" stroke="white" stroke-width="2"/>
<path stroke="white" stroke-width="3.2" d="M0 -20V20M-20 0H20M-14 -14L14 14M-14 14L14 -14"/>
<circle r="8.5"/><circle r="3.5" fill="black"/>)svg";
    for(auto Offset:{"<g transform=\"translate(66 85)\">","<g transform=\"translate(244 85)\">"})
    {
        Body+=Offset; Body+=Wheel; Body+="</g>";
    }
    return Body;
}
inline FAnsiString Suspension()
{
    FAnsiString Out=Mirror(R"svg(
<rect x="21" y="42" width="35" height="72" rx="5"/>
<path d="M27 43V114M50 43V114M38 43V114M32 43V114M44 43V114" stroke="black" stroke-width="2.5"/>
<path d="M27 48L38 55L50 48M27 59L38 66L50 59M27 70L38 77L50 70M27 81L38 88L50 81M27 92L38 99L50 92M27 103L38 110L50 103" fill="none" stroke="black" stroke-width="2.7"/>
<path d="M57 55H64L69 61L74 38L87 38L82 97H76L70 92H57Z"/>
<path stroke="white" stroke-width="4" fill="none" d="M62 65L103 42L157 57M65 89L115 79L155 87M78 41L111 23L155 17M91 44L103 84M101 42L153 26M109 74L79 84"/>
<path d="M76 42L82 26L96 18L103 29L92 42Z M100 44L152 28L158 34L158 52L125 49Z M108 75L157 67V86L113 85Z"/>
<g stroke="white" fill="black" stroke-width="3.7"><circle cx="100" cy="41" r="5"/><circle cx="67" cy="89" r="4.5"/><circle cx="113" cy="80" r="5"/><circle cx="89" cy="26" r="5.3"/><circle cx="147" cy="17" r="6"/></g>
<g stroke="white" stroke-width="4.2"><path d="M99 17L108 31M107 15L116 29M115 14L124 28M123 13L132 27M131 12L140 26"/></g>
<g fill="black"><circle cx="133" cy="41" r="3.3"/><circle cx="145" cy="38" r="3.4"/><circle cx="130" cy="79" r="3.3"/><circle cx="143" cy="78" r="3.3"/></g>)svg");
    Out+=R"svg(<path d="M142 34L160 29L178 34L168 55H152Z M143 76L148 66H172L177 76V86H143Z"/><circle cx="160" cy="42" r="5" fill="black"/><circle cx="160" cy="76" r="4.2" fill="black"/>)svg";
    return Out;
}
inline FAnsiString Brakes()
{
    FAnsiString Out=R"svg(
<g transform="translate(99 65)">
<circle r="54" fill="none" stroke="white" stroke-width="4"/>
<circle r="47"/><circle r="28" fill="black"/><circle r="24"/><circle r="11" fill="black"/>)svg";
    for(int I=0;I<12;++I)
    {
        Out+=FAnsiString::Printf("<g transform=\"rotate(%d)\">",I*30);
        Out+="<path d=\"M3 -32L-4 -44\" stroke=\"black\" stroke-width=\"3\"/><circle cx=\"10\" cy=\"-37\" r=\"2.6\" fill=\"black\"/>";
        if(I%2==0) Out+="<circle cy=\"-17\" r=\"3.1\" fill=\"black\"/>";
        Out+="</g>";
    }
    Out+=R"svg(
<path d="M-38 -45L-25 -24Q-40 0 -25 24L-38 45L-53 40Q-76 0 -53 -40Z" stroke="black" stroke-width="4"/>
<path d="M-44 -26Q-56 0 -44 26" stroke="black" stroke-width="5" fill="none"/></g>
<path d="M174 31L186 16H203L207 24H229L234 16H249L267 31V96L254 113H236L231 104H206L202 113H185L174 99Z"/>
<rect x="183" y="31" width="75" height="66" rx="9" fill="black"/>
<rect x="188" y="36" width="29" height="55" rx="4"/><rect x="224" y="36" width="29" height="55" rx="4"/>
<path d="M192 48L205 37M192 63L215 43M192 77L215 57M192 91L215 71M209 90L215 84M228 48L241 37M228 63L251 43M228 77L251 57M228 91L251 71M245 90L251 84" stroke-width="3" stroke="black"/>)svg";
    return Out;
}
inline FAnsiString ArmorPlate()
{
    FAnsiString Out=Mirror(R"svg(
<path d="M44 17H86L123 33H166V98H123L86 114H44Z" fill="none" stroke="white" stroke-width="8" stroke-linejoin="round"/>
<path d="M53 26H78V105H53Z M84 40L111 48V83L84 92Z M116 39H124V92H116Z"/>
<path d="M53 38L78 26M53 53L78 41M53 68L78 56M53 83L78 71M53 98L78 86" stroke="black" stroke-width="3"/>
<path d="M40 42H30V90H40M134 53V79H166V53Z"/>
<circle cx="101" cy="36" r="3"/><circle cx="101" cy="95" r="3"/>
<circle cx="95" cy="65" r="5" fill="black"/>)svg");
    Out+="<path fill=\"black\" d=\"M147 33H173V98H147Z\"/><path d=\"M139 29H181V37H139Z M139 94H181V102H139Z M155 44H165V87H155Z M139 61H181V71H139Z\"/>";
    return Out;
}

inline FAnsiString Canisters()
{
    FAnsiString Out=Mirror(R"svg(
<g transform="rotate(-15 121 66)">
<path d="M92 106V46Q92 32 108 29V23H128V29Q144 32 144 46V106Q144 119 132 119H104Q92 119 92 106Z"/>
<path fill="black" d="M95 46H141V50H95Z M95 89H141V93H95Z M95 108H141V112H95Z M116 56L105 73H116L110 86L132 67H120L126 56Z"/>
<rect x="101" y="12" width="34" height="7" rx="2"/><path d="M114 5H122V24H114Z"/>
<path d="M88 45H148V41H88Z M88 99H148V95H88Z"/>
</g>
<path d="M92 25Q53 4 58 54L65 89Q68 109 47 109H29" stroke="white" stroke-width="5" fill="none"/>
<rect x="24" y="102" width="14" height="13" rx="2"/><circle cx="57" cy="53" r="11"/><circle cx="57" cy="53" r="7" fill="black"/>
<path stroke="white" d="M57 55L62 48" stroke-width="3"/>)svg");
    return Out;
}

inline FAnsiString Blueprint(int Id)
{
    switch(Id)
    {
        case 0: return Chassis(false);
        case 1: return Chassis(true);
        case 2: return Suspension();
        case 3: return Brakes();
        case 4: return ArmorPlate();
        case 5: return Canisters();
        default: return {};
    }
}
}
