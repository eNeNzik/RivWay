"""Weather response used by the island material builder.

One sky atlas feeds daylight, the underside of an incoming front, and the
reflection beyond screen space. Rain uses the surveyed road's tangent basis.
No screen-aligned rain texture, billboard atlas, or new world texture pool.
"""

# RGB solar vector points towards the sun even below the horizon. The moon
# follows the opposite arc, matching the directional key light at night.
DOME = r"""
float3 ray=-V;
float z=saturate(ray.z);
float day=Arc.x;
float gold=Arc.y;
float storm=Air.x;
float dust=Air.y;
float east=Arc.z;
float into=saturate(dot(ray,Sun));
float horizon=pow(1.-z,4.1);
float dazzle=pow(into,41.);
float sunUp=smoothstep(-.039,.031,Sun.z);
// Match the illumination probes. Blur only their hard, stationary solar
// peaks; the moving key below owns the disc and its surrounding aureole.
float3 vaultRay=normalize(float3(ray.xy,max(.055,z)));
float3 skyClear=TextureCubeSampleLevel(FairSky,FairSkySampler,vaultRay,1.15).rgb;
float3 skyGrey=TextureCubeSampleLevel(GreySky,GreySkySampler,vaultRay,1.31).rgb;
float3 measured=lerp(skyClear,skyGrey,smoothstep(.075,.945,storm));
measured=measured/(.69+.72*max(measured.r,max(measured.g,measured.b)));
float3 blue=lerp(float3(.037,.168,.453),float3(.478,.646,.84),horizon)
            +min(.79,SkyTint)*float3(.161,.297,.472);
blue=lerp(blue,measured*float3(.83,1.02,1.28),.34*smoothstep(.016,.17,z));
blue+=float3(1.,.733,.437)*(.193*pow(into,4.)+.63*dazzle);
float3 amber=lerp(float3(1.,.354,.086),float3(1.,.553,.372),east);
float glow=pow(into,4.);
float3 after=lerp(float3(.034,.084,.214),float3(.384,.203,.26),pow(1.-z,2.8));
after=lerp(after,amber*(.73+glow*.94),horizon*(.46+.54*glow));
after+=amber*(.098+.84*glow+1.61*dazzle)*exp(-z*3.);
float3 dusk=lerp(float3(.0023,.0042,.0128),float3(.032,.049,.086),horizon);
float3 moon=normalize(float3(-Sun.xy,-Sun.z*.78));
float lunation=smoothstep(.122,.279,-Sun.z);
[branch] if (day<.995)
{
    // A sparse continuous star field with a pixel footprint at the zenith.
    float2 st=ray.xy*(153./(.98+z));
    float2 cell=floor(st);
    float3 h=frac(float3(cell.xyx)*float3(.1031,.1030,.0973));
    h+=dot(h,h.yzx+33.33);
    h=frac((h.xxy+h.yxx)*h.zyx);
    float2 offsetFromStar=frac(st)-(.18+.64*h.xy);
    float w=clamp(length(fwidth(st)),.084,.498);
    float star=1.-smoothstep(.0,w*.724+.042,length(offsetFromStar));
    float a=smoothstep(.948,.998,h.z)*smoothstep(.021,.34,z);
    dusk+=lerp(float3(.67,.819,1.),float3(1.,.91,.69),h.x)
          *a*star*(.324+.121*sin(h.y*39.+Seconds*.83))*saturate(.268/w);
    float3 off=ray-moon;
    float r=length(off);
    float softness=max(.00051,.55*fwidth(r));
    float disk=1.-smoothstep(.011-softness,.011+softness,r);
    float3 tangent=normalize(cross(moon,float3(0,0,1)));
    float x=dot(off,tangent)/.011;
    float terminator=saturate(.72-.47*x);
    float relief=.82+.13*Thin.g+.073*sin(961.*ray.y)*sin(472.*ray.x);
    dusk+=float3(.663,.793,1.)*lunation*(disk*relief*terminator*2.3
         +.15*exp(-r*38.)+.04*exp(-r*7.1));
}
float3 dome=lerp(dusk,blue,day);
dome=lerp(dome,after,gold);
dome=lerp(dome,float3(.79,.581,.376)*(day*.805+.023),dust*horizon*.475);
float veil=Thin.b*(.066+.321*Thin.g)*smoothstep(.035,.31,z);
float3 haze=lerp(float3(.037,.052,.085),float3(1.155,1.274,1.39),day);
dome=lerp(dome,lerp(haze,amber*.569,gold),veil);
float opening=.046*(Thin.b-.47)+.083*(Low.g-.46);
float mask=saturate(Bank.r*.932+.108*Thin.r-.052+storm*.22+opening)*smoothstep(.01,.172,z);
float3 shade=lerp(float3(.33,.409,.531),float3(2.12,2.09,2.03),pow(Bank.g,1.59));
float edge=1.-smoothstep(.12,.81,Bank.r);
shade+=float3(1.,.791,.642)*dazzle*(.62+1.64*edge);
float3 sunsetShade=lerp(float3(.132,.075,.132),amber*(.683+.96*glow),Bank.g);
shade=lerp(shade*float3(.026,.029,.041),shade,day);
shade=lerp(shade,sunsetShade,gold);
float3 sky=lerp(dome,shade,mask);
float mass=saturate(Low.r+.164*Thin.r-.059*Thin.b);
float heap=smoothstep(.327,.81,mass+opening*.71)*smoothstep(.013,.154,z);
float through=smoothstep(.17,.91,Low.g-.179*mass+.108*Thin.g);
float3 base=lerp(float3(.244,.297,.378),float3(1.79,1.781,1.75),through);
float mild=saturate(1.4-.96*mass);
float rim=smoothstep(.327,.462,mass)*(1.-smoothstep(.441,.725,mass));
base+=float3(1.,.859,.727)*(rim*(.244+.26*Low.g)+mild*dazzle*1.4);
base=lerp(base*float3(.016,.021,.032),base,day);
base=lerp(base,lerp(float3(.064,.045,.097),amber*(.77+glow),through)+
          amber*rim*(.287+.814*glow),gold);
sky=lerp(sky,base,heap*.893);
mask=1.-(1.-mask)*(1.-heap);
float disk=1.-smoothstep(.0043,.0079+gold*.0024,length(ray-Sun));
sky+=lerp(float3(1.,.84,.63),amber,gold)*sunUp*(1.-.943*mask)*(disk*31.+pow(into,521.)*2.65);
// The grey ceiling is not a flat tint. Transmitted light separates two
// layers of ragged scud, brightening the distant rain curtain.
float thickness=saturate(.503*Bank.r+.332*Low.r+.34*Thin.b);
float tint=saturate(.5+.42*Low.g-.77*thickness+.237*Bank.g);
float3 cloud=lerp(float3(.038,.055,.083),float3(.478,.539,.62),tint*tint);
cloud+=float3(.097,.116,.136)*glow*(1.-thickness);
cloud=lerp(cloud,measured*float3(.384,.456,.572),.29);
cloud=lerp(cloud,float3(.288,.333,.397),pow(1.-z,8.));
cloud*=lerp(float3(.065,.084,.127),float3(1,1,1),day);
cloud+=amber*.214*glow*gold;
return lerp(sky,cloud,storm*(.81+.18*storm));
"""

# Efflux above 5 percent grade and on exposed expansion joints keeps pools
# away from bridge ironwork. UV and XY are in metres. Film.r/g/b are the
# wet asphalt fraction, stored water and current rainfall respectively.
BASIN = r"""
[branch] if (Film.x+Film.y < .001) return float4(0.,0.,0.,0.);
int3 flags=(int3)round(Tag.rgb*255.);
if ((flags.z&2)!=0) return float4(0.,0.,0.,0.);
float3 p=World*.01;
float2 plan=p.xy/11.5+float2(770.,725.);
float2 coast=float2(416.-31.*cos(plan.x/94.)-plan.y,plan.x-488.);
float zone=1.-smoothstep(-15.,3.,min(coast.x,coast.y));
float roof=(flags.x==0 && flags.y==1)?
    1.-smoothstep(-.24,.42,max(abs(UV.x)-5.09,abs(UV.y)-12.16)):0.;
float soaked=Film.x*zone*(1.-roof);
float3 wall=cross(ddx(p),ddy(p));
float pitch=length(wall.xy)/max(.0000001,abs(wall.z));
float live=zone*Film.y*(1.-roof)*(1.-smoothstep(.036,.119,pitch));
// One continuous surveyed height field across road sections. Broad
// depressions collect connected sheets of water. Smaller pockets on their
// skirts break up the shoreline. Do not displace it by individual stones.
float2 span=fwidth(p.xy);
float footprint=max(span.x,span.y);
[branch] if (live<.048) return float4(soaked,0.,0.,0.);
float2 q=p.xy+.41*sin(p.yx*.83+.59*sin(p.xy*1.91));
q=float2(.783*q.x+.622*q.y,.783*q.y-.622*q.x)*float2(.278,.194);
float hollows=.512;
float scale=.53;
float frequency=.278;
[unroll] for (int octave=0; octave<3; ++octave)
{
    // Independent integer cell hashes keep metre-scale variation even at
    // the far side of the island. Interpolate the same shared corners.
    uint2 id=asuint(int2(floor(q)));
    uint4 h=(id.x+uint4(0,1,0,1))*1597334677u+(id.y+uint4(0,0,1,1))*3812015801u;
    h=(h^(h>>16))*2246822519u;
    h=(h^(h>>13))*3266489917u;
    float4 z=float4(h>>8)*(1./16777216.);
    float2 t=frac(q);
    t=t*t*(3.-2.*t);
    float depth=lerp(lerp(z.x,z.y,t.x),lerp(z.z,z.w,t.x),t.y);
    hollows+=(depth-.5)*scale*(1.-smoothstep(.17,.72,frequency*footprint));
    q=float2(1.91*q.x-1.47*q.y,1.47*q.x+1.91*q.y)+float2(15.81,43.34);
    scale*=.56;
    frequency*=2.41;
}
float basin=hollows+.036*Track+.063*Cuts.r-.023*Ink.a-.081*(Coarse.b-.5)
            -.035*(Tar.b-.466)-.01*(Pores.g-.75);
// The damp perimeter stays wider than the sparkly aggregate at all
// distances. Grow both the wet shore and its smooth core as rain collects.
float edge=.098+min(.121,footprint*.105);
float threshold=.95-.376*live;
float pool=smoothstep(threshold-edge,threshold+edge,basin)*smoothstep(.048,.695,live);
pool*=1.-smoothstep(.05,.3,Metal.b);
float2 ripple=0.;
[branch] if (pool>.012 && Film.b>.01)
{
    // A short, paired wavefront around each impact. Vary delay and centre
    // per cell. Suppress subpixel rings before temporal sampling.
    float2 cell=UV*2.14;
    float3 h=frac(floor(cell.xyx)*float3(.1031,.103,.0973));
    h+=dot(h,h.yzx+33.33);
    h=frac((h.xxy+h.yxx)*h.zyx);
    float age=frac(Seconds*(.98+.164*h.r)+h.b);
    float2 d=frac(cell)-(.294+.412*h.xy);
    float r=length(d);
    float range=r-age*.53;
    float front=(1.-smoothstep(.016,.081,abs(range)))*(1.-smoothstep(.017,.31,r));
    float wave=sin(range*71.)*front*(1.-smoothstep(.006,.064,max(span.x,span.y)));
    ripple=wave*Film.b*.046*d/max(r,.001);
}
return float4(soaked,pool,ripple);
"""

ROAD_REFLECTION = r"""
// The lit surface gets nearby objects via SSR and off-screen rays from the
// HDR sky light. Keep the additive component small so reflected silhouettes
// remain dark. No bright disc of a second sun under heavy clouds.
// Road paint contains retroreflective glass beads. Return light in a narrow
// lobe around the emitter. At a side view the lane markings are diffuse.
float3 beads=0.;
float level2=dot(Aim,Aim);
[branch] if(level2>.0001)
{
    float3 delta=(P-Lamps)*.01;
    float distance2=dot(delta,delta);
    float reach=dot(delta,Aim)*rsqrt(level2);
    float3 toward=-delta*rsqrt(max(.01,distance2));
    float angle=saturate(dot(V,toward));
    float radius=1.04+.19*max(0.,reach);
    float side2=max(.0,distance2-reach*reach);
    float beam=1.-smoothstep(.12,1.,side2/(radius*radius));
    float facing=smoothstep(.944,.999,angle);
    float range=smoothstep(0.,2.5,reach)*(1.-smoothstep(19.,83.,reach));
    float3 pigment=Paint.r*float3(.88,.942,1.)+Paint.g*float3(.979,.621,.158)+Paint.b*float3(.254,.791,.658);
    float3 chips=float3(.013,.016,.021)*(.49+.77*Grain.g);
    beads=(pigment*(.317+.253*Grain.r)+chips)*facing*beam*range*sqrt(level2)*(1.-.612*Pool.y);
}
float3 face=cross(ddx(P),ddy(P));
[branch] if (Pool.y<.001) return beads;
float3 n=face*rsqrt(max(dot(face,face),1.e-16));
float3 r=reflect(-V,n);
float horizon=pow(1.-saturate(r.z),3.1);
float fres=pow(1.-saturate(abs(dot(n,V))),3.7);
float sun=saturate(dot(r,Solar));
float3 vault=lerp(float3(.48,.62,.84),float3(.91,.88,.83),horizon);
float3 glint=pow(sun,182.)*float3(1.,.673,.431);
return beads+(vault*(.012+.038*fres)+glint*.079)*Tint*Pool.y;
"""

# The angle of the raindrop itself is determined in 3D (wind - camera
# velocity). Opacity, edge softness and the head of each streak are all
# analytical. The smaller dry elements use separate silhouettes.
DRIFT = r"""
float k=floor(UV.x*.5);
float2 d=(UV-float2(k*2.,0.))*2.-1.;
float2 w=max(fwidth(d),.016);
float r=length(d);
float grey=1.;
float cover=0.;
if(k<.5)
{
    float streak=(1.-smoothstep(.06,.95,abs(d.x)))*(1.-smoothstep(.52,1.,abs(d.y)));
    cover=streak*(.77+.23*d.y);
    // Soft tapered streak and a glint at the leading drop.
    float head=1.-smoothstep(.04,.353,length(float2(.71*d.x,d.y-.596)));
    grey=1.02+1.16*pow(saturate(d.y),4.)+.865*head;
    cover*=.94+.06*head;
}
else if(k<1.5)
{
    float q=abs(r-.75);
    cover=1.-smoothstep(.0,.15+w.y*.31,q);
    cover*=1.-smoothstep(.29,.63,w.y);
}
else if(k<2.5)
{
    // Saltating sand in a fine veil. A dry flow is denser at its foot.
    float2 p=d*float2(3.8,2.4);
    float clump=sin(p.x+1.1*cos(1.8*p.y)+Seconds*.51);
    float grit=sin(p.y*7.47+sin(3.7*p.x+Seconds))+sin(p.y*3.01-p.x*1.77);
    float billow=sin(p.x*1.83-Seconds*.93+sin(p.y*4.31+p.x*1.76+Seconds*.87));
    float stream=sin(10.4*p.y+billow*2.+.76*sin(p.x*5.3-Seconds*1.47));
    float keep=1.-smoothstep(.014,.098,w.y);
    float low=smoothstep(-.89,.032,-d.y);
    cover=(1.-smoothstep(.05,1.,r))*saturate(.532+.186*clump+.099*grit+
            .153*billow+keep*stream*.113)*(.76+.39*low);
    grey=.938+.124*clump+.091*billow;
}
else if(k<3.5)
{
    cover=(1.-smoothstep(.04,1.,r))*(1.-.85*abs(d.x));
    grey=1.34;
}
else if(k<4.5)
{
    // Curved seed husks and split awns above the grain fields.
    float width=.41*sqrt(saturate(1.-d.y*d.y));
    float ridge=d.x-.271*(1.-d.y*d.y);
    cover=1.-smoothstep(width-.068,width+.12,abs(ridge));
    cover*=1.-smoothstep(.85,1.,abs(d.y));
    grey=.77+.36*smoothstep(-.096,.097,ridge);
}
else if(k<6.5)
{
    float edge=k<5.5 ? .71+.167*cos(5.*atan2(d.y+.00001,d.x+.00001)) :
        .845-.38*abs(d.y+.183)+.13*sin(11.*d.y);
    cover=1.-smoothstep(edge-.035,edge+.073,r);
    float fold=d.x-.11*(1.-d.y*d.y);
    float feather=max(.027,min(.23,w.x*.68));
    float vein=1.-smoothstep(.012,.064+feather,abs(fold));
    float rib=pow(saturate(cos(29.*d.y-16.*abs(fold))),5.);
    float edgeFade=1.-smoothstep(.06,.19,w.y);
    grey=.711+.239*vein+.28*(.5-.5*d.x)+.163*edgeFade*rib;
    cover*=1.-.24*edgeFade*smoothstep(.51,.73,r)*(1.-rib);
}
else
{
    // Fireflies or longer optical bloom on a hot lens. No opaque quad.
    float radius=dot(d,d);
    cover=exp(-radius*5.6);
    grey=.41+3.76*exp(-radius*63.);
}
return float2(saturate(cover*Alpha),grey);
"""
