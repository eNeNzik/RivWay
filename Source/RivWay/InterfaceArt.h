#pragma once
#include "Dashboard.h"
namespace RivHUD
{
UTexture2D* WorldSymbol(FRivGame& Game,int Kind);
}

// Original, scale-independent artwork. Each small badge uses a 48-unit
// square. White adds coverage, black cuts a hole (including soft edges).
// Long vehicle plates are drawn separately in a 320 x 132 view box.
namespace RivHUD::Art
{
inline const char* BadgePath(int Id)
{
    switch(Id)
    {
        case Exit: return R"svg(
<path fill="none" stroke="white" stroke-width="3.8" stroke-linecap="round" d="M5 14V7Q5 4 8 4H41Q44 4 44 7V41Q44 44 41 44H8Q5 44 5 41V34"/>
<path d="M3 24L15 12H23L14 21H33V27H14L23 36H15Z"/>)svg";
        case Grid: return R"svg(
<g fill="none" stroke="white" stroke-width="2.6"><path d="M4 4H14V14H4Z M19 4H29V14H19Z M34 4H44V14H34Z M4 19H14V29H4Z M34 19H44V29H34Z M4 34H14V44H4Z M19 34H29V44H19Z M34 34H44V44H34Z"/></g><rect x="18" y="18" width="12" height="12" rx="1"/>)svg";
        case List: return R"svg(
<path d="M4 7H11V14H4Z M4 20H11V27H4Z M4 33H11V40H4Z M15 7H44V14H15Z M15 20H44V27H15Z M15 33H44V40H15Z"/>)svg";
        case Auto: return R"svg(
<path d="M3 16L8 17L12 11Q14 8 24 8Q34 8 36 11L40 17L45 16L46 20L42 22Q45 25 44 31L43 39H36L35 36H13L12 39H5L4 31Q3 25 6 22L2 20Z"/>
<path fill="black" d="M10 19L14 12Q24 10 34 12L38 19Q24 17 10 19Z M6 24L15 26L18 30L8 28Z M42 24L33 26L30 30L40 28Z M15 33L18 31H30L33 33Z"/>)svg";
        case Tech: return R"svg(
<g fill="none" stroke="white" stroke-width="3.4"><circle cx="24" cy="24" r="17.5"/><circle cx="24" cy="24" r="9"/><path d="M24 1V12M24 36V47M1 24H12M36 24H47"/></g><circle cx="24" cy="24" r="3"/>)svg";
        case Style: return R"svg(
<path d="M9 28L22 15L33 26L20 39Z M5 30L18 43L15 46L2 33Z M23 10L28 5L35 12L42 5L46 9L39 16L43 20L37 26Z M23 34L25 36L19 42L17 40Z"/>
<path fill="black" d="M13 27L21 19L23 21L15 29Z"/>)svg";
        case Tune: case Motor: return R"svg(
<path d="M3 14L15 3L18 6L6 17Z M7 18L19 7L23 11L19 16L26 27L23 31L13 21L10 22Z M45 14L33 3L30 6L42 17Z M41 18L29 7L25 11L29 16L22 27L25 31L35 21L38 22Z"/>
<circle cx="24" cy="35" r="10"/><circle cx="24" cy="35" r="5.2" fill="black"/>)svg";
        case Law: return R"svg(
<path d="M24 2Q31 8 43 7L42 23Q41 37 24 46Q7 37 6 23L5 7Q17 8 24 2Z"/>
<path fill="black" d="M24 6Q31 11 39 11L38 23Q37 34 24 41Q11 34 10 23L9 11Q17 11 24 6Z"/>
<path d="M24 10L27 19L36 20L29 26L31 35L24 30L17 35L19 26L12 20L21 19Z"/>)svg";
        case Flag: return R"svg(
<path d="M5 4H9V45H5Z M11 6C21 1 31 12 44 6V29C31 35 21 24 11 29Z"/>
<path fill="black" d="M11 6L18 5V13L11 14Z M24 6L31 8V16L24 14Z M37 9L44 6V14L37 16Z M18 13L24 14V21L18 20Z M31 16H37V23H31Z M11 21L18 20V28L11 29Z M24 21L31 23V31L24 29Z M37 23L44 21V29L37 31Z"/>)svg";
        case Clock: return R"svg(
<g fill="none" stroke="white" stroke-width="3.8" stroke-linecap="round"><circle cx="24" cy="24" r="19.4"/><path d="M24 11V24L33 29"/></g><circle cx="24" cy="24" r="3.3"/>)svg";
        case Arrow: return R"svg(<path d="M24 2L43 45L24 36L5 45Z"/>)svg";
        case Service: return R"svg(
<path d="M40 9L31 18L26 13L35 4Q25 1 20 9Q18 14 19 19L5 33Q1 38 6 43Q11 47 15 43L30 28Q37 29 41 24Q46 18 40 9Z"/><circle cx="11" cy="38" r="3" fill="black"/>)svg";
        case Person: return R"svg(
<path d="M4 43V40C4 34 13 33 18 30L19 26Q16 24 15 19Q12 17 14 14C12 8 17 3 24 3C31 3 36 8 34 14Q36 17 33 19Q32 24 29 26L30 30C35 33 44 34 44 40V43Z"/>)svg";
        case Lock: return R"svg(
<rect x="7" y="19" width="34" height="25" rx="4"/><path fill="none" stroke="white" stroke-width="5.5" d="M13 20V14A11 11 0 0 1 35 14V20"/>
<circle fill="black" cx="24" cy="29" r="4"/><path fill="black" d="M22 31H26L27 39H21Z"/>)svg";
        case Speed: return R"svg(
<path stroke="white" fill="none" stroke-width="4.2" d="M7 38A20 20 0 1 1 41 38M8 26H13M12 14L16 18M24 9V15M35 26H40"/>
<path d="M21 26L39 12L27 31Z"/><circle cx="24" cy="29" r="4.6"/>)svg";
        case Handling: return R"svg(
<circle cx="24" cy="24" r="19.8" stroke="white" stroke-width="4.5" fill="none"/>
<path d="M4 17Q24 23 44 17V22Q26 24 27 43H21Q22 24 4 22Z"/><circle cx="24" cy="24" r="8"/><circle cx="24" cy="24" r="3.7" fill="black"/>)svg";
        case Disc: return R"svg(
<circle cx="21" cy="24" r="18" fill="none" stroke="white" stroke-width="4"/><circle cx="21" cy="24" r="8" fill="none" stroke="white" stroke-width="5"/>
<path d="M32 11L41 9Q50 24 41 39L32 37Q37 24 32 11Z"/><path d="M21 10V13M21 35V38M7 24H10M12 14V17M12 31V34" stroke="white" stroke-width="3"/>)svg";
        case Armor: case Shield: return R"svg(
<path fill="none" stroke="white" stroke-width="3.8" d="M24 4L42 10L40 27Q38 36 24 44Q10 36 8 27L6 10Z"/>
<path d="M21 13H27V20H34V26H27V33H21V26H14V20H21Z"/>)svg";
        case Bottle: return R"svg(
<path d="M16 4H32V9H27V12Q37 14 37 21V40Q37 44 33 44H15Q11 44 11 40V21Q11 14 21 12V9H16Z"/>
<path fill="black" d="M14 19H34V22H14Z M14 35H34V38H14Z M18 33V24H21L27 29V24H30V33H27L21 28V33Z"/>)svg";
        case Wave: return R"svg(
<circle cx="24" cy="24" r="5"/><path d="M16 16Q9 24 16 32M32 16Q39 24 32 32M10 10Q-3 24 10 38M38 10Q51 24 38 38" fill="none" stroke="white" stroke-width="4" stroke-linecap="round"/>)svg";
        case Boost: return R"svg(
<path d="M2 9H9L19 24L9 39H2L12 24Z M15 9H22L32 24L22 39H15L25 24Z M28 9H35L45 24L35 39H28L38 24Z"/>)svg";
        case Bolt: return R"svg(<path d="M30 2L6 28H21L16 46L42 19H26Z"/>)svg";
        case Heat: return R"svg(
<path d="M20 45C15 36 19 32 24 25Q24 33 30 35Q33 32 33 29Q37 39 29 45C47 40 46 21 33 13Q35 19 31 22C32 11 23 9 27 2C17 5 17 18 12 20L12 14C2 27 5 40 20 45Z"/>)svg";
        case Signal: return R"svg(
<path stroke="white" stroke-width="4.2" stroke-linecap="round" fill="none" d="M4 18Q24 1 44 18M10 25Q24 13 38 25M16 32Q24 25 32 32"/><circle cx="24" cy="38" r="4"/>
<path stroke="black" stroke-width="8" d="M8 5L43 40"/><path stroke="white" stroke-width="4" d="M6 6L42 42"/>)svg";
        case Mine: return R"svg(
<path stroke="white" stroke-width="4" d="M24 2V46M2 24H46M9 9L39 39M9 39L39 9"/><circle cx="24" cy="24" r="16"/>
<circle cx="24" cy="24" r="9" fill="black"/><circle cx="24" cy="24" r="4"/>)svg";
        case Spikes: return R"svg(<path d="M2 36H46V41H2Z M3 33L9 11L15 33Z M17 33L24 5L31 33Z M33 33L39 11L45 33Z"/>)svg";
        case Check: return R"svg(<path d="M3 25L9 19L19 29L39 8L45 14L19 40Z"/>)svg";
        case Star: return R"svg(<path d="M24 2L30 17L46 18L34 29L38 45L24 36L10 45L14 29L2 18L18 17Z"/>)svg";
        case Place: return R"svg(<path d="M24 46Q7 27 7 19A17 17 0 1 1 41 19Q41 27 24 46Z"/><circle cx="24" cy="19" r="8" fill="black"/>)svg";
        case House: return R"svg(
<path d="M2 20L24 3L46 20V26L24 9L2 26Z M7 25L24 12L41 25V44H34V26H14V44H7Z M16 28H32V32H16Z M16 34H32V37H16Z"/>)svg";
        case Pump: return R"svg(
<path d="M4 44V39H7V8Q7 4 11 4H27Q31 4 31 8V39H34V44Z"/><rect x="11" y="9" width="16" height="12" rx="1.5" fill="black"/>
<path fill="none" stroke="white" stroke-width="3.6" d="M30 23Q36 23 36 29V34C36 40 43 40 43 34V15L35 7"/><path d="M38 11V17Q38 21 43 21V15Z"/>)svg";
        case Twin: return R"svg(
<path d="M10 5L13 4L35 43L32 45Z M38 5L35 4L13 43L16 45Z M15 6Q27 12 37 5L45 18Q35 25 23 19Z M32 6L25 19Q13 25 3 18L10 5Q21 12 32 6Z"/>)svg";
        case Flare: return R"svg(
<path d="M18 3H30V7H18Z M30 9L14 30H24L21 44L39 23H28Z"/><path d="M20 42A16 16 0 1 1 26 10" fill="none" stroke="white" stroke-width="4"/>)svg";
        case Chevron: return R"svg(<path d="M4 19L24 7L44 19V25L24 13L4 25Z M4 32L24 20L44 32V38L24 26L4 38Z"/>)svg";
        case Cog: return R"svg(
<path d="M20 2H28L30 8L35 10L40 8L44 15L40 20V27L45 32L41 39L34 37L29 40L28 46H20L19 40L14 37L7 39L3 32L8 27V20L4 15L8 8L13 10L18 8Z"/>
<circle cx="24" cy="24" r="11" fill="black"/><circle cx="24" cy="24" r="6"/>)svg";
        case Network: return R"svg(
<g fill="none" stroke="white" stroke-width="3.1"><circle cx="24" cy="24" r="20"/><ellipse cx="24" cy="24" rx="9" ry="20"/><path d="M6 16Q24 20 42 16M6 32Q24 28 42 32"/></g>)svg";
        case ControlsIcon: return R"svg(<path d="M5 10H43Q46 10 46 14V34Q46 38 43 38H5Q2 38 2 34V14Q2 10 5 10Z"/><path stroke="black" stroke-width="4" stroke-dasharray="5 3" d="M6 17H42M6 24H42"/><path stroke="black" stroke-width="4" d="M13 31H35"/>)svg";
        case ReturnKey: return R"svg(
<path d="M9 3H39Q45 3 45 9V39Q45 45 39 45H25Q19 45 19 39V31Q19 28 16 28H9Q3 28 3 22V9Q3 3 9 3Z"/>
<path d="M18 9L9 16L18 23V18H37V9H33V14H18Z" fill="black"/>)svg";
        case TipDown: return R"svg(<path d="M2 12H46L24 36Z"/>)svg";
        case MarkerTip: return R"svg(<path d="M3 10H45L24 38Z"/>)svg";
        case MouseWheel: return R"svg(
<rect x="11" y="3" rx="13" width="26" height="42" fill="none" stroke="white" stroke-width="3.4"/>
<rect x="21" y="9" width="6" height="15" rx="3"/>)svg";
        case WayTurn: return R"svg(<path d="M3 24L24 3L45 24L39 29L28 18V45H20V18L9 29Z"/>)svg";
        case RankRing: return R"svg(
<circle cx="24" cy="24" r="18" fill="none" stroke="white" stroke-width="3.2"/>
<circle cx="24" cy="24" r="20.2" fill="none" stroke="white" stroke-width="3" stroke-dasharray="2.65 5.28"/>)svg";
        case Rim: return R"svg(
<circle cx="24" cy="24" r="20" stroke="white" stroke-width="2.8" fill="none"/><circle cx="24" cy="24" r="6"/>
<path d="M23 23L17 5L24 20L31 5L25 23L41 13L28 24L44 26L26 26L40 37L25 28L31 43L24 30L17 43L22 28L8 37L21 26L4 26L20 24L7 13Z" stroke="white" stroke-width="1.6"/>
<circle cx="24" cy="24" r="3" fill="black"/>)svg";
        case AwardMedal: return R"svg(
<path d="M24 2L44 13V35L24 46L4 35V13Z"/>
<path fill="black" d="M24 6L40 15V33L24 42L8 33V15Z"/>
<path d="M24 9L28 19L39 20L30 27L33 37L24 31L15 37L18 27L9 20L20 19Z"/>)svg";
        case ScorePlate: return R"svg(
<path d="M0 10Q0 7 1 6L5 1H43L47 6Q48 7 48 10V29Q48 31 47 32L43 45Q42 47 41 47H7Q6 47 5 45L1 32Q0 31 0 29Z"/>)svg";
        case DisplayIcon: return R"svg(
<rect x="2" y="5" width="44" height="31" rx="3"/>
<rect x="5.5" y="8.5" width="37" height="24" rx="1.4" fill="black"/>
<path d="M8 30L17.6 18L23 25L30.5 14.4L40 30ZM21 35H27V40H34V43.5H14V40H21Z"/>
<circle cx="14" cy="14.5" r="3.1"/>)svg";
        case SunShadow: return R"svg(
<circle cx="24" cy="24" r="12" fill="none" stroke="white" stroke-width="3.5"/>
<path d="M24 12A12 12 0 0 0 24 36Z"/>
<path d="M24 2V7M24 41V46M2 24H7M41 24H46M8.5 8.5L12 12M36 36L39.5 39.5M8.5 39.5L12 36M36 12L39.5 8.5" stroke="white" stroke-width="3.4" stroke-linecap="round"/>)svg";
        case TexelGrid: return R"svg(
<path d="M10 7H38L45 41H3Z" fill="none" stroke="white" stroke-width="3.4" stroke-linejoin="round"/>
<path d="M10 7H19.3L18.7 15H8.4ZM28.7 7H38L39.6 15H29.3ZM18.7 15H29.3L30.1 26H17.9ZM6 26H17.9L17 41H3ZM30.1 26H42L45 41H31Z"/>)svg";
        case ReflectIcon: return R"svg(
<path d="M3 23L15 9L23 18L32 5L45 23Z"/>
<path d="M7 28H41L37 32H11ZM14 36H34L30 40H18ZM22 44H26L24 46Z"/>)svg";
        case ScaleFrame: return R"svg(
<path d="M4 18V6H16M32 6H44V18M44 30V42H32M16 42H4V30" fill="none" stroke="white" stroke-width="3.5" stroke-linecap="round"/>
<path d="M15 31L33 13M23 13H33V23M25 35H14V24" fill="none" stroke="white" stroke-width="3.4" stroke-linecap="round" stroke-linejoin="round"/>)svg";
        case SampleIcon: return R"svg(
<path d="M4 33H14V23H24V13H34V4" fill="none" stroke="white" stroke-linejoin="round" stroke-width="3.5"/>
<path d="M9 44L44 9" stroke="white" stroke-width="4" stroke-linecap="round"/>)svg";
        case LatencyIcon: return R"svg(
<path d="M4 16H15M1 24H11M6 32H15M16 9A19 19 0 1 1 16 39" stroke="white" fill="none" stroke-width="3.4" stroke-linecap="round"/>
<path d="M28 11L17 27H25L22 38L36 21H27L31 11Z"/>)svg";
        case FramesIcon: return R"svg(
<g fill="none" stroke="white" stroke-linecap="round" stroke-linejoin="round" stroke-width="3.3"><path d="M34 9V5H3V28H7M40 15V11H9V34H13"/><rect x="15" y="17" width="30" height="24" rx="2"/></g>
<path d="M26 22L37 29L26 36Z"/>)svg";
        case Speaker: return R"svg(
<path d="M3 16H12L24 6V42L12 32H3Z"/>
<path fill="none" stroke="white" stroke-width="3.5" stroke-linecap="round"
 d="M30 16C35 20 35 28 30 32M36 9C46 17 46 31 36 39"/>)svg";
        default: return nullptr;
    }
}
}
