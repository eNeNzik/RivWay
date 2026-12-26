#pragma once
#include "DriveModel.h"
#include <initializer_list>

// Dimensions in metres. Colours are sRGB. Primitive 0 box, 1 cylinder, 2 cone.
namespace RivWay
{
struct Part
{
    double x,y,z, length,width,height;
    unsigned rgb;
    int kind = 0;
    double yaw = 0, pitch = 0, roll = 0;
    int hub = -1;
};
template<class Emit> void BuildPad(Emit emit)
{
    constexpr unsigned paint = 0xf3f1df, edge = 0xf65920, dark = 0x25343d;
    emit(Part{0,0,-.15,2*HalfPad,2*HalfPad,.3,0x505b63});
    emit(Part{0,0,-.65,450,450,.64,0x879969});
    for (int side : {-1,1})
    {
        const double d = side*49.6;
        emit(Part{0,d,.012,99.2,.18,.02,paint});
        emit(Part{d,0,.012,.18,99.2,.02,paint});
        for(int i=0;i<20;i++)
        {
            double v = -47.5 + 5*i;
            unsigned tint = i%2 ? paint : edge;
            emit(Part{v,side*50.22,.22,4.99,.44,.44,tint});
            emit(Part{side*50.22,v,.22,.44,4.99,.44,tint});
        }
        for(int i=-4;i<=4;i++)
        {
            const double p = i*10.;
            emit(Part{p,side*48.8,.025,.12,1.4,.01,paint});
            emit(Part{side*48.8,p,.025,1.4,.12,.01,paint});
        }
        for(int i=-3;i<=3;i++)
        {
            double p = i*10.;
            emit(Part{p,side*3.5,.012,5,.14,.02,paint});
            emit(Part{p,side*4.4,.04,.46,.46,.08,dark});
            emit(Part{p,side*4.4,.405,.43,.43,.69,edge,2});
            emit(Part{p,side*4.4,.42,.23,.23,.095,paint,1});
        }
        for (int i=0; i<40; ++i)
        {
            double a = (i+.5)*Pi/20;
            emit(Part{13*std::cos(a),side*24+13*std::sin(a),.014,2.07,.16,.02,0xffc34d,0,a*180/Pi+90});
        }
    }
    for(int i=0;i<14;i++)
        for(int j=0;j<2;j++)
            emit(Part{-29.+.5*j,-3.25+.5*i,.02,.50,.50,.02,(i+j)%2 ? dark : paint});
    for (int i=0;i<54;i++)
    {
        double a = 2*Pi*i/54;
        double r = 79+(i*17)%23;
        double x=r*std::cos(a), y=r*std::sin(a);
        double h=5+(i*13)%9;
        emit(Part{x,y,1.35,.7,.7,2.75,0x594336});
        emit(Part{x,y,h*.5+1.1,5.,5.,h,i%2 ? 0x265451u : 0x35695eu,2});
        if(i%2==0) emit(Part{x*1.7,y*1.7,4.,87.,76.,42.+(i*37)%55,0x6b8790,2});
    }
}
template<class Emit> void BuildCar(Emit emit)
{
    constexpr unsigned body = 0xf66321, trim = 0x182631, glass = 0x234455, white = 0xfff4d9;
    emit(Part{0,0,.58,3.95,1.7,.55,body});
    emit(Part{0,0,.32,3.99,1.72,.15,trim});
    emit(Part{-.22,0,1.084,2.08,1.51,.50,glass});
    emit(Part{-.24,0,1.36,2.17,1.59,.10,white});
    emit(Part{.855,0,1.085,.08,1.49,.56,glass,0,0,-24});
    emit(Part{-1.29,0,1.085,.08,1.50,.55,glass,0,0,14});
    emit(Part{-1.985,0,.54,.04,.52,.18,white});
    emit(Part{1.985,0,.52,.035,.84,.23,trim});
    for (int side : {-1,1})
    {
        emit(Part{-.4,side*.762,1.08,.105,.034,.52,trim});
        emit(Part{-1.20,side*.761,1.08,.14,.035,.52,body});
        emit(Part{.60,side*.87,1.018,.20,.16,.14,trim});
        emit(Part{-1.98,side*.606,.697,.05,.42,.19,0xc71525});
        emit(Part{1.98,side*.60,.70,.05,.44,.19,white});
        for(int axle : {-1,1})
        {
            const int hub = (axle>0 ? 0 : 2) + (side>0 ? 1 : 0);
            emit(Part{0,0,0,WheelRadius*2,WheelRadius*2,.24,0x142029,1,0,0,90,hub});
            emit(Part{0,side*.123,0,.414,.414,.035,0xcdd2cf,1,0,0,90,hub});
            emit(Part{0,side*.145,0,.31,.014,.08,trim,0,0,0,0,hub});
        }
    }
}
}
