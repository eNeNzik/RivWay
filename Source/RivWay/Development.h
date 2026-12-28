#pragma once
#include "CoreMinimal.h"
#include "DriveModel.h"

namespace RivWay
{
struct Adjustment
{
    const TCHAR* label;
    double Balance::*member;
    double min,max,step=.05;
};
inline constexpr Adjustment Adjustments[]={
    {TEXT("Максимальна швидкість"),&Balance::speed,.4,1.25},
    {TEXT("Поворотливість"),&Balance::steering,.25,2},
    {TEXT("Міцність"),&Balance::armour,.25,2},
    {TEXT("Шкода від удару"),&Balance::damage,0,3},
    {TEXT("Розгін"),&Balance::accel,.25,2},
    {TEXT("Гальмування"),&Balance::brakes,.25,2},
    {TEXT("Ручне гальмо"),&Balance::handbrake,.25,2},
    {TEXT("Відновлення зчеплення"),&Balance::grip,.25,2},
    {TEXT("Задній хід"),&Balance::reverse,.5,1.8},
    {TEXT("Гальмування двигуном"),&Balance::coast,0,3},
    {TEXT("Кут повороту коліс"),&Balance::lock,.5,1.6},
    {TEXT("Реакція на кермо"),&Balance::response,.25,2},
    {TEXT("Залежність від швидкості"),&Balance::fade,0,2},
    {TEXT("Дрифт"),&Balance::drift,0,2},
    {TEXT("Тяга нітро"),&Balance::boost,0,2},
    {TEXT("Обмеження швидкості"),&Balance::speedLimit,.5,2},
    {TEXT("Час відриву (с)"),&Balance::escapeTime,1,15,.5},
    {TEXT("Час затримання (с)"),&Balance::arrestTime,1,10,.5}
};
inline constexpr int RecoveryRow=int(std::size(Adjustments));
}
