#pragma once
#include <cmath>
// Metres, radians. X forward, Y right, Z up.
namespace RivWay
{
constexpr double HalfPad = 50.0, Pi = 3.14159265358979323846, Wheelbase = 2.36, WheelRadius = 0.335;
inline double Limit(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}
inline double Approach(double v, double target, double delta)
{
    return v + Limit(target - v, -delta, delta);
}
struct Car
{
    double x = -34, y = 0, heading = 0, speed = 0, steer = 0, wheelAngle = 0;
    bool contact = false;
    void Update(double dt, int gas, int turn, bool brake)
    {
        if (dt <= 0) return;
        dt = Limit(dt, 0, 0.25);
        const int steps = static_cast<int>(std::ceil(dt * 120));
        const double h = dt / steps;
        contact = false;
        for (int i = 0; i < steps; ++i)
        {
            const double target = brake ? 0 : (gas > 0 ? 18 : (gas < 0 ? -7 : 0));
            const double accel = brake ? 14 : (!gas ? 3 : (speed * gas < 0 ? 10 : 6));
            speed = Approach(speed, target, accel * h);
            steer = Approach(steer, turn * (0.55 / (1 + 0.075 * std::abs(speed))), 2.6 * h);
            const double ds = speed * h;
            const double yaw = ds * std::tan(steer) / Wheelbase;
            const double nx = x + std::cos(heading + yaw * 0.5) * ds;
            const double ny = y + std::sin(heading + yaw * 0.5) * ds;
            heading = std::remainder(heading + yaw, 2 * Pi);
            const double c = std::abs(std::cos(heading)), s = std::abs(std::sin(heading));
            const double bx = HalfPad - 2.02 * c - 0.97 * s;
            const double by = HalfPad - 2.02 * s - 0.97 * c;
            x = Limit(nx, -bx, bx);
            y = Limit(ny, -by, by);
            if (x != nx || y != ny)
            {
                speed = 0;
                contact = true;
            }
            else wheelAngle = std::remainder(wheelAngle + ds / WheelRadius, 2 * Pi);
        }
    }
};
}
