"""Road finish. All distances in metres. See RoadPaint.h for the UV layout.

Pixel coverage comes from the projected footprint, also on a wet road seen
at a grazing angle. The paint is part of the asphalt, including side roads
and traffic islands. The drain covers and mechanical joints are flush.
"""

MARKS=r"""
struct Stroke
{
    float ink(float x,float halfWidth,float px)
    {
        // Integrate a symmetric strip. A subpixel mark cannot cover
        // more than its physical share of the pixel.
        return saturate((halfWidth+.5*px-abs(x))/px)-saturate((.5*px-halfWidth-abs(x))/px);
    }
    float repeatAt(float x,float interval)
    {
        return (frac(x/interval+.5)-.5)*interval;
    }
};
Stroke F;
int3 attr=(int3)round(255.*Tag.rgb);
int kind=attr.x;
int detail=attr.y;
int flags=attr.z;
float x=UV.x;
float d=abs(x);
float y=UV.y;
// Use the footprint perpendicular to a stripe. An L1 width makes the
// same line 41% softer at 45 degrees than on a straight. Keep a small
// safety margin on diagonals for the one-sample tail of the footprint.
float2 crossLane=float2(ddx(x),ddy(x));
float px=clamp(max(length(crossLane),.78*dot(abs(crossLane),float2(1.,1.))),.0022,2.5);
float py=clamp(fwidth(y),.0035,24.);
float lx=Local.x,ly=Local.y;
float sx=clamp(fwidth(lx),.0025,2.);
float sy=clamp(fwidth(ly),.0045,15.);
float k=abs(ly);
bool isBay=detail==1;
bool lot=detail==2;
bool apron=kind==0;
bool leftSide=x<0.;
bool town=(flags&1)!=0;
bool tunnel=(flags&2)!=0;
bool noMark=(flags&8)!=0;
bool median=(flags&16)!=0;
bool serviceSide=leftSide==((flags&32)!=0);
float outer=(leftSide?Width.x:Width.y)-d;
float white=0.,ochre=0.,aqua=0.;
float age=Grit.b-.46;
// A worn edge should not crawl from one side of a subpixel stripe
// to the other. Blend toward the nominal paint width at distance.
float stable=smoothstep(.061,.245,px);
float erode=(.035*age+.012*(Coarse.b-.46)+.043*(Chip.b-.5))*(1.-stable);
float small=1.-smoothstep(.063,.341,px);
float dash=F.ink(F.repeatAt(y-1.5,12.),1.96,py);
dash=lerp(dash,.3267,smoothstep(5.,13.,py));
float gap=(leftSide?Clip.x:Clip.y);
if((detail==7 && leftSide)||(detail==8 && !leftSide)) gap=min(gap,lx);
float edgeCover=saturate(.5+gap/py);
if(!apron)
{
    float fog=.711;
    float fogDist=outer-fog;
    if(serviceSide && isBay)
    {
        // The diverging shoulder has a short, closer-spaced guide.
        float sweep=smoothstep(31.,40.,k)*(1.-smoothstep(94.,103.,k));
        edgeCover=lerp(1.,F.ink(F.repeatAt(y,4.),.905,py),sweep)*smoothstep(23.,26.,k);
        fogDist=outer-.711+.214*sweep;
    }
    if(serviceSide && lot) edgeCover*=smoothstep(10.49,10.74,k);
    white=F.ink(fogDist+erode,.081+erode,px)*edgeCover;
    if(!noMark)
    {
        if(kind==1)
        {
            // A continuous yellow centreline on bends and through a bore.
            if(median) ochre=F.ink(d-.159+erode,.067+erode,px);
            else ochre=dash*F.ink(d,.081+erode,px);
        }
        if(kind==2 || kind==4)
        {
            float stripe=kind==4 ? 8.6666667 : 5.35;
            float lane=F.ink(d-stripe+erode,.091+erode,px);
            if(kind==4) lane+=F.ink(d-2.*stripe+erode,.091+erode,px);
            white=max(white,lane*(tunnel?1.:dash));
            ochre=F.ink(d-.19,.076+erode,px);
        }
        if(kind==3)
        {
            white=max(white,F.ink(d,.096+erode,px)*dash);
            float flare=leftSide?Width.x:Width.y;
            if(flare>9.12)
            {
                float gore=smoothstep(7.93,8.15,d)*smoothstep(.913,1.006,outer);
                float ticks=F.ink(F.repeatAt(y-.766*d,3.),.202,px+py);
                white=max(white,gore*max(ticks,F.ink(d-8.24,.085,px)));
            }
        }
    }
}
if(isBay)
{
    // Local origin sits on the pump pass, 6 m out from the main road.
    // Hatched noses around the drums and an outlined waiting lane.
    float q=lx+5.509;
    float border=.887-smoothstep(22.,30.,k)*.87;
    float endBox=1.-smoothstep(29.5,30.5,k);
    float bars=F.ink(F.repeatAt(k+abs(q)*.818,1.11),.152,sx+sy);
    float pad=F.ink(abs(q)-border,.087,sx)*endBox;
    white=max(white,pad);
    ochre=max(ochre,bars*saturate(.5+(border-.144-abs(q))/sx)*smoothstep(20.4,21.6,k)*endBox);
    white=max(white,F.ink(lx-3.39,.074,sx)*(1.-smoothstep(23.,31.,k)));
    white=max(white,F.ink(lx+3.076,.083,sx)*(1.-smoothstep(21.,26.,k)));
    float bayEdge=F.ink(k-9.32,.101,sy)*F.ink(lx-.15,3.225,sx);
    white=max(white,bayEdge);
    float service=F.ink(abs(lx-.15)-2.71,.051,sx)*F.ink(k,9.24,sy);
    aqua=max(aqua,service);
    if(k>30. && k<88.)
    {
        // Three painted arrows, parallel to each approach tangent.
        float n=clamp(round((k-36.)/21.),0.,2.);
        float offset=k-36.-21.*n;
        float mid=lx+(n<.5?0.:n<1.5?2.973:7.419);
        float skew=(n<.5?0.:n<1.5?.238:.165);
        float lateral=mid+skew*offset;
        float longi=offset-skew*mid;
        float axial=F.ink(longi-.31,1.852,sy)*F.ink(lateral,.181,sx);
        float head=F.ink(abs(lateral)-(longi+2.496)*.622,.225,sx+sy*.61);
        head*=F.ink(longi+1.767,.994,sy);
        aqua=max(aqua,max(head,axial));
    }
}
if(lot)
{
    float lane=F.ink(k-4.7,.067,sy)*F.ink(lx+2.51,2.315,sx);
    float lip=F.ink(lx+.427,.105,sx)*F.ink(ly,4.73,sy);
    float stop=F.ink(lx+4.89,.089,sx)*F.ink(ly,4.77,sy);
    white=max(white,max(lane,stop));
    ochre=max(ochre,lip);
    float hatch=F.ink(F.repeatAt(lx-.75*k,1.035),.15,sx+.75*sy);
    ochre=max(ochre,hatch*F.ink(lx+1.66,1.07,sx)*F.ink(k-6.14,1.17,sy));
}
if(detail>=3 && detail<=5)
{
    bool crossing=town || detail==5;
    float lane=saturate(.5+(lx-.46)/sx)*saturate(.5+(outer-.676)/px);
    if(crossing)
    {
        float pos=detail==5 ? 0. : 2.841;
        float stripe=F.ink(F.repeatAt(lx,.961),.258,sx);
        float zebra=F.ink(ly-pos,1.73,sy)*saturate(.5+(outer-.947)/px);
        white=max(white,zebra*stripe);
        ochre*=1.-F.ink(ly-pos,2.643,sy);
    }
    if(detail==3)
    {
        white=max(white,lane*F.ink(ly,.236,sy));
        float cells=max(abs(lx-3.38),abs(ly+4.33));
        float octagon=max(cells,(abs(lx-3.38)+abs(ly+4.33))*.7071);
        float outline=F.ink(octagon-1.198,.099,max(sx,sy));
        // Condensed road stencil, stretched in the direction of travel.
        // The four glyphs are made from straight strokes and return bends.
        float tx=lx-3.38,ty=ly+4.33;
        float sx0=tx+.681;
        float glyph=max(abs(sx0)-.179,abs(ty)-.536);
        float bridges=min(abs(ty),abs(abs(ty)-.478))-.06;
        float spine=abs(sx0+(ty>0.?.13:-.13))-.05;
        float S=max(glyph,min(bridges,spine));
        float T=max(max(abs(tx+.213)-.207,abs(ty)-.536),min(.42-ty,abs(tx+.213)-.059));
        float2 o=max(abs(float2(tx-.255,ty))-float2(.054,.383),0.);
        float O=abs(length(o)-.105)-.053;
        float2 bowl=max(abs(float2(tx-.711,ty-.259))-float2(.054,.129),0.);
        float P=min(abs(length(bowl)-.101)-.053,max(abs(tx-.568)-.055,abs(ty)-.536));
        float stop=saturate(.5-min(min(S,T),min(O,P))/max(sx,.63*sy));
        white=max(white,max(outline,stop));
    }
    if(detail==4)
    {
        float teeth=abs(F.repeatAt(lx+.169,.825));
        float tr=saturate(.5+(.36+.402*ly-teeth)/(sx+.41*sy))*F.ink(ly+.426,.445,sy);
        white=max(white,lane*tr);
        float scale=abs(lx-3.436)+(ly+6.3)*.525;
        float triangleInk=F.ink(scale-1.55,.113,sx+sy*.53)*F.ink(ly+4.978,1.529,sy);
        white=max(white,max(triangleInk,F.ink(ly+6.394,.109,sy)*F.ink(lx-3.436,1.65,sx)));
    }
}
// Flakes and dark pinholes in the thermoplastic, following the stone field.
float hollows=saturate((.365-Grit.b)*5.016+(.751-Grit.r)*2.1);
float wear=.914-.281*Polish-.631*hollows-.731*max(0.,.459-Chip.b)-.31*max(0.,Coarse.g-.69);
float chip=saturate(.842-.877*Cuts.r-.481*Cuts.g+1.61*age+.991*(Coarse.b-.455));
wear*=lerp(.927,.431+.569*chip,small);
float farFade=1.-smoothstep(.96,2.45,px);
float value=saturate(lerp(wear,.88,stable*.84)*farFade);
float3 paint=saturate(float3(white,ochre,aqua))*value;
return float4(paint,saturate(max(paint.r,max(paint.g,paint.b))));
"""

FIXINGS=r"""
// The depressions are shallow, below the resolution of the suspension.
int3 attr=(int3)round(255.*Tag.rgb);
float x=UV.x,d=abs(x);
float y=UV.y;
float edge=(x<0.?Width.x:Width.y)-d;
float px=max(.001,fwidth(x)),py=max(.001,fwidth(y));
float p=max(px,py);
float vis=1.-smoothstep(.039,.22,p);
float sx=clamp(px,.003,.041),sy=clamp(py,.003,.069);
float depth=0.,metal=0.,shade=1.,radial=0.;
float nearline=min(1.,max(0.,(x<0.?Clip.x:Clip.y)*3.));
if(attr.x>0 && attr.y!=1 && attr.y!=2 && (attr.z&8)==0)
{
    bool town=(attr.z&1)!=0;
    bool bridge=(attr.z&4)!=0;
    if(!town && !bridge && (attr.z&2)==0)
    {
        float ay=(frac(y*3.+.5)-.5)/3.;
        float dx=(edge-.367)/.168,dy=ay/.080;
        float rib=1.-smoothstep(.74,1.027,max(abs(dx),dy*dy+.13*dx*dx));
        float gap=smoothstep(.058,.101,frac(y/12.));
        depth-=rib*.009*nearline*gap;
        shade-=rib*.195*nearline*gap;
    }
    if(town || bridge)
    {
        // Cast iron gutter inlet with twin rails and a shallow concrete frame.
        float dy=(frac((y+sign(x)*7.8)/24.+.5)-.5)*24.;
        float ax=abs(edge-.348),ay=abs(dy);
        float outer=saturate(.5+(.281-ax)/sx)*saturate(.5+(.477-ay)/sy)*nearline;
        float rim=saturate(.5+(.211-ax)/sx)*saturate(.5+(.414-ay)/sy)*outer;
        float blade=abs(frac(dy*15.+.5)-.5)/15.;
        float slot=saturate(.5+(.018-blade)/sy)*saturate(.5+(.163-ax)/sx)*saturate(.5+(.368-ay)/sy);
        slot*=saturate(.5+(ax-.021)/sx);
        metal=max(metal,rim*(1.-slot*.92));
        depth+=outer*.003+rim*(.002-.012*slot);
        shade=lerp(shade,1.426-.693*rim-.653*rim*slot,outer);
    }
    if(town && !bridge)
    {
        float2 delta=float2(x-3.824,(frac((y-9.717)/48.+.5)-.5)*48.);
        float r=length(delta);
        float trim=saturate(.5+(.373-r)/sx);
        float face=saturate(.5+(.318-r)/sx);
        float ridges=abs(frac(dot(delta,float2(.711,.703))*23.)-.5);
        float hatch=abs(frac(dot(delta,float2(-.703,.711))*23.)-.5);
        float knurl=saturate(.5+(.149-min(ridges,hatch))/(.012+sx*24.));
        float seam=1.-smoothstep(.005,.011+sx,abs(r-.324));
        float bead=1.-smoothstep(.002,.006+sx,abs(r-.236));
        float cap=1.-smoothstep(.062,.074+sx,r);
        metal=max(metal,trim*(1.-seam));
        depth+=trim*.006-.012*seam+.003*bead+.002*knurl*face;
        shade=lerp(shade,.761-.611*seam+.457*bead+.33*cap+.384*knurl,trim);
    }
    if(attr.y==6)
    {
        float along=abs(Local.y);
        float seat=saturate(.5+(.153-along)/sy);
        float flange=saturate(.5+(.108-along)/sy);
        float finger=(frac(x*9.+.5)-.5);
        float teeth=1.-smoothstep(.14,.235+sx*6.,abs(finger));
        float groove=abs(Local.y-.042*(teeth*2.-1.));
        float rubber=saturate(.5+(.014-groove)/sy)*flange;
        float stud=length(float2((frac(x*4.5+.5)-.5)/4.5,along-.083));
        float bolt=1.-smoothstep(.008,.014+sx,stud);
        metal=max(metal,flange*(1.-.932*rubber));
        depth+=.003*seat-.014*rubber+.005*bolt;
        shade=lerp(shade,.526+flange*(.734+.58*bolt-1.171*rubber),seat);
        radial=flange;
    }
}
float close=1.-smoothstep(.078,.315,p);
return float4(lerp(1.,shade,close),vis*depth,metal*close,radial*close);
"""

# A utility cut through the base course, resurfaced in a newer grade.
# The 96 m chain coordinate wraps at a multiple of the segment repeat.
# The chip map roughens the saw-cut edge without moving paint or lane UVs.
INLAY=r"""
int3 flag=(int3)round(Tag.rgb*255.);
float2 foot=max(fwidth(UV),.001);
float along=frac((UV.y+7.)/24.)-.5;
float side=sign(frac((UV.y+7.)/48.)-.5);
float across=UV.x*side;
float x=across-2.97-.071*(along*24.);
float w=1.35+.52*(Coarse.b-.5)+.126*(Fracture.b-.5);
float len=2.083+.133*x+.41*(Coarse.b-.5);
float2 edge=abs(float2(x,along*24.))-float2(w,len);
edge+=(Fracture.b-.5)*.217+(Grain.b-.5)*.09;
float2 aa=max(.011,.512*foot);
float2 inside=1.-smoothstep(-aa,aa,edge);
float2 strip=1.-smoothstep(.016,.046+aa,abs(edge));
float g=inside.x*inside.y;
float border=max(strip.y*inside.x,strip.x*inside.y)*(1.-smoothstep(.043,.36,max(foot.x,foot.y)));
float mask=flag.x!=0 && (flag.z&4)==0 ? smoothstep(.482,.586,Region.b) : 0.;
return float2(g,border)*mask;
"""

WEAR=r"""
int3 attr=(int3)round(255.*Tag.rgb);
float width=attr.x==2?5.35:attr.x==4?8.6666667:attr.x==3?4.16667:6.27;
float lateral=abs(RoadUV.x);
float wheelAxis=abs(frac(lateral/width)-.5)*width;
if(attr.y==1 && attr.x==0) wheelAxis=abs(RoadUV.x);
// Small changes of line within each lane break up the two wear bands.
float drift=.137*sin(RoadUV.y*.19634954)+.197*(Mask.b-.482);
float r=abs(wheelAxis-.813+drift);
float wheel=1.-smoothstep(.087,.407,r);
float track=1.-smoothstep(.184,1.36,r);
float tone=saturate(.57+2.9*(Field.b-.475)+2.3*(Mask.b-.45));
tone*=1.-.62*smoothstep(.188,.357,Cuts.b-.50);
return (.515*wheel+.584*track)*tone;
"""

# Three coats of material meet at the service road. The wheel paths,
# UV origin and forecourt corners are part of the drivable polygon.
COATS=r"""
int3 attr=(int3)round(255.*Tag.rgb);
float2 pixel=max(fwidth(UV),.004);
float2 p=abs(UV);
float deck=((attr.z&4)!=0)?.78:.0;
float fast=(attr.x==2 || attr.x==4)?.693:.171;
float renew=saturate(fast+.174*Track+.978*Cuts.g-.621*Cuts.r+deck*.36);
float fill=0.,drip=0.,seam=0.;
if(attr.x==0)
{
    float2 box=attr.y==1?float2(5.081,12.217):float2(6.431,12.1);
    float2 cover=saturate(.5+(box-p)/pixel);
    fill=cover.x*cover.y;
    // Four expansion cuts along the slab. Preserve the appearance of
    // an uninterrupted flat floor when the joint is smaller than a pixel.
    float2 gap=abs(frac(UV/3.+.5)-.5)*3.;
    float2 w=saturate(.5+(.0095-gap)/pixel)-saturate(.5-(.0095+gap)/pixel);
    seam=max(w.x,w.y)*fill;
    float2 axis=attr.y==1?float2(.93,4.5):float2(2.654,5.4);
    float2 delta=float2(p.x-axis.x,abs(p.y-axis.y));
    float r=length(delta*float2(1.,.622));
    float noise=fracture.b*.437+Field.b*.563;
    drip=fill*(1.-smoothstep(.123,.756,r+.207-.58*noise));
    drip*=saturate(.77+4.6*(noise-.512));
}
return float4(renew,fill,drip,seam);
"""

# Smooth value noise on a rotated world grid. The irregular course size
# breaks the repeat of the base tile without a new texture or UV seam.
COURSE=r"""
float2 p=World.xy*float2(.00163,.00134);
float2 q=float2(.83*p.x-.557*p.y,.557*p.x+.83*p.y);
float2 a=floor(q),t=frac(q);
t=t*t*(3.-2.*t);
float4 n=dot(a,float2(1.,127.))+float4(0.,1.,127.,128.);
float4 f=frac(n*.1031);
f*=f+33.33;
float4 h=frac(f*(f+f));
float low=lerp(lerp(h.x,h.y,t.x),lerp(h.z,h.w,t.x),t.y);
float2 dx=fwidth(q);
return (low*2.-1.)*(1.-smoothstep(.168,.62,max(dx.x,dx.y)));
"""

BUMPS=r"""
// Convert the height of the rebates to a tangent-space slope via the
// inverse local Jacobian, preserving the gradient through every bend.
float2 da=ddx(RoadUV),db=ddy(RoadUV);
float h=Hardware.y+.0011*Ink.a-.0047*Dress.w+.0029*Repair.x-.0021*Repair.y;
float dx=ddx(h),dy=ddy(h);
float area=da.x*db.y-db.x*da.y;
float2 slope=float2(db.y*dx-da.y*dy,da.x*dy-db.x*dx);
slope=clamp(slope*sign(area)/max(.000000001,abs(area)),-.603,.603);
float gloss=saturate(.543*Track+.812*Wet+.21*Repair.x);
float2 fine=Micro.xy*(.932-.347*gloss-.278*Ink.a);
float pour=1.-smoothstep(.152,.481,Cuts.g);
fine+=Gravel.xy*(.934-.532*gloss-.397*Ink.a)*lerp(.54,1.,pour);
float2 layer=lerp(Asphalt.xy,Race.xy,Dress.x);
layer=lerp(layer,Pad.xy,Dress.y);
float2 wear=Bond.xy*(.94-.38*Wet)*(1.-.793*Dress.y);
fine=fine*(.789-.267*Dress.y)+layer*(.854-.489*gloss)*(1.-.734*Ink.a);
float2 road=(fine+wear)*(1.-.83*Hardware.b)-slope;
// Deep water levels the aggregate. Keep the shape of the painted line
// visible under the water, without embossing it on the reflecting surface.
return normalize(float3(lerp(road*(1.-.224*Pool.x),road*.013+Pool.zw,Pool.y),1.));
"""

STONE=r"""
float fine=Grit.b-.461;
float low=Tar.b-.464;
float broken=Chip.b-.501;
float spread=max(fwidth(RoadUV.x),fwidth(RoadUV.y));
float contrast=1.-.29*smoothstep(.045,.283,spread);
float aggregate=1.065+contrast*(fine*1.569+broken*1.993)+low*.471+(Wash.b-.51)*.407+.092*Course;
float milling=(frac((RoadUV.x+.23)/3.79+.5)-.5)*3.79;
float joint=1.-smoothstep(.005,.037+abs(broken)*.09,abs(milling)+.075*broken);
float brake=smoothstep(3.,11.,-Local.y)*(1.-smoothstep(14.,20.,-Local.y));
float stain=saturate(.3+1.938*low+broken);
float drag=1.-smoothstep(.067,.152,abs(abs(Local.x-3.348)-.807));
int detail=(int)round(Tag.g*255.);
if(detail==3 || detail==4) aggregate-=drag*.397*brake*stain;
aggregate-=joint*.21*(1.-smoothstep(.037,.35,fwidth(RoadUV.x)));
float scatter=(Grit.g-.75)*.252;
float sealed=1.-.56*Cuts.r-.352*Cuts.g;
float val=max(.052,aggregate+scatter-.182*Track+.706*(Cuts.b-.5))*max(.137,sealed);
float3 film=lerp(float3(1.128,1.103,1.061),float3(.661,.703,.756),Wet);
float3 luminance=float3(.312,.49,.198);
float grade=clamp(dot(Asphalt,luminance)/.227,.319,2.2);
float fineCut=clamp(dot(Race,luminance)/.0117,.181,2.879);
float fleck=lerp(grade,fineCut,Dress.x);
float3 stone=C*val*film*clamp(.329+.721*fleck,.389,2.971);
float3 aggregateTone=lerp(Asphalt/.227,Race/.0117,Dress.x);
stone=lerp(stone,stone*aggregateTone,.163);
// Fresh binder, rough cut perimeter and pale, trafficked aggregate.
float fresh=clamp(.668+1.37*fine+1.74*broken,.381,1.18);
stone=lerp(stone,stone*fresh*float3(.943,.987,1.04),Repair.x*.78);
stone*=1.-.53*Repair.y;
float dry=saturate(.69-Wet-.28*Track);
stone+=dry*smoothstep(.043,.191,broken+fine*.35)*float3(.031,.026,.018);
float3 full=Pad*float3(1.104,1.163,1.239)*film;
full*=clamp(.968+fine*.88-.081*Track-.316*Cuts.r-.321*Cuts.g,.283,1.616);
full*=1.-.31*Dress.z-.618*Dress.w;
stone=lerp(stone,full,Dress.y);
float3 metal=float3(.196,.184,.159)*clamp(.833+low, .32,1.1);
float3 slab=lerp(stone,metal,Hardware.b*.83);
float beads=.93+fine*.981+low*.568-.191*Wet;
beads+=broken*.816;
float3 stripe=(float3(.792,.759,.683)*Ink.r+float3(.899,.467,.063)*Ink.g+float3(.184,.791,.613)*Ink.b);
float strength=(1.-Hardware.a);
// Wet asphalt absorbs more diffuse light. Painted markings retain contrast.
float3 solid=slab*(1.-.363*Pool.x)*(1.-.281*Pool.y);
return (solid*(1.-Ink.a*strength)+stripe*beads*strength*(1.-.164*Pool.x))*Hardware.r;
"""
