"""Plan and elevation tangencies for the playable end panels (metres)."""
from collections import namedtuple

# The last section across a bumper is narrower than the wing. The four
# values per end are additional taper per side, upper radius, extra roll
# at the outer shoulder, and how much of the bow spans the centre panel.
Return=namedtuple('Return','taper radius roll bow')
# Back first. The squared-off muscle cars and estates retain a short
# throat. Round, low GTs start turning much further inboard.
SHAPES={
    'GT3':       ((75,91,63,.57),(82,86,66,.62)),
    'Challenger':((31,48,24,.19),(39,59,30,.24)),
    'M4':        ((56,72,46,.41),(48,76,48,.35)),
    'RS5':       ((48,70,45,.33),(49,74,48,.38)),
    'Stingray':  ((49,53,36,.34),(60,65,47,.43)),
    'Huayra':    ((70,86,54,.49),(76,81,60,.59)),
    'F8':        ((57,71,47,.42),(71,81,52,.52)),
    'M750':      ((66,85,60,.46),(75,76,56,.58)),
    'Chiron':    ((62,78,56,.29),(79,84,64,.44)),
    'Revuelto':  ((48,47,34,.29),(54,56,41,.49)),
    'Charger':   ((49,71,45,.36),(56,72,49,.33)),
    'M5':        ((54,73,49,.37),(53,78,50,.37)),
    'Panamera':  ((74,86,63,.55),(70,88,64,.54)),
    'RS6':       ((42,57,38,.27),(48,71,43,.32)),
    'ZR1':       ((46,54,38,.34),(58,66,46,.41)),
    'Utopia':    ((72,83,61,.54),(81,79,66,.61)),
    'F812':      ((56,74,44,.39),(67,72,48,.47)),
    'Senna':     ((47,53,42,.33),(59,65,43,.46)),
    'Divo':      ((51,63,47,.31),(60,67,52,.38)),
    'STO':       ((45,49,34,.30),(52,56,38,.41))}


class Corner:
    def __init__(self,c,k):
        a=Return(*SHAPES[c.name][int(k>0)])
        self.taper=a.taper*.001
        self.radius=a.radius*.001
        self.roll=a.roll*.001
        self.axis=c.a+c.arch
        self.span=c.L-self.axis
        self.reach=min(c.style.corner if k>0 else c.section.aft*.001,.47*self.span)
        self.bow=a.bow
        # Join the side and the end with the same plan-view tangent.
        # dX/dv at the endpoint of the side is span - (reach + radius).
        # On the end, dY/du is the remaining half-width. Solve for the
        # slope of the outer sweep, leaving the inner bow independent.
        half=c.W-c.inset(k*c.L)-self.taper
        slope=(c.inset(k*c.L)-c.inset(k*(c.L-.0001)))/.0001
        dy=slope*self.span+4*self.taper
        gradient=half*(self.span-self.reach-self.radius)/(dy*self.reach)
        self.edge_slope=gradient
        self.power=max(2.,(gradient-2*self.bow)/(1-self.bow))

    def fraction(self,x):
        return max(0.,min(1.,(abs(x)-self.axis)/self.span))

    def sweep(self,x,u):
        v=self.fraction(x)
        # Continue the tangent beyond the skin for inlaid trim.
        edge=min(1.,u)
        if self.edge_slope<2.:
            # A short, strongly tapered nose needs a flatter end tangent.
            # Keep zero slope on the centre line even on the 750S.
            q=edge**2*(1+(2-self.edge_slope)*(1-edge))
        else:
            q=self.bow*edge**2+(1-self.bow)*edge**self.power
        if u>1:
            q+=(u-1)*self.edge_slope
        return (self.radius+self.reach*q)*v*v*(2-v)
