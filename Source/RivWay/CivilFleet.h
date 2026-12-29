#pragma once

namespace RivWay
{
// Traffic-only geometry. The first three slots replace the former saloon,
// hatchback and estate in saves. IDs start directly after the two garages.
// Blender also reads this table. Axle spacing, mean track, loaded tyre
// radius and roof height are in metres.
struct CivilVehicle
{
    const char *make, *model, *mesh;
    int year;
    double wheelbase, track, tyre, roof;
    int paint;
};
constexpr CivilVehicle CivilFleet[]={
    {"Toyota","Corolla XLE","Corolla",2020,2.7,1.534,0.316,1.435,8},
    {"Renault","Clio V","Clio",2019,2.583,1.507,0.309,1.44,1},
    {"Škoda","Octavia Combi","Octavia",2020,2.686,1.539,0.329,1.468,5},
    {"Ford","Maverick XLT Hybrid","Maverick",2022,3.076,1.603,0.36,1.745,2},
    {"Mercedes-Benz","E 450 4MATIC","E450",2021,2.939,1.599,0.337,1.468,8},
    {"Honda","CR-V Hybrid","CRV",2020,2.66,1.605,0.366,1.689,4},
    {"Nissan","Leaf Plus","Leaf",2021,2.7,1.536,0.319,1.575,1},
    {"Volkswagen","Golf 1.4 TSI","Golf",2019,2.637,1.535,0.316,1.477,9},
    {"Kia","Soul GT-Line","Soul",2020,2.6,1.571,0.331,1.6,0},
    {"ЗАЗ","968М","ZAZ",1987,2.16,1.22,0.286,1.37,5}
};
constexpr int CivilModels=sizeof(CivilFleet)/sizeof(CivilVehicle);
static_assert(CivilModels==10);
}
