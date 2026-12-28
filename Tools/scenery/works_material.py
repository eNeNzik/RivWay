"""Shared world-space boundaries for short groundcover and packed earth.

See GroundPlans.h. Each 32 m parcel has a list of oriented footprints.
No projected flat decals or per-object planes to float over a hillside.
"""

def inputs(api):
    u=api['u']
    table=api['node']('TextureObjectParameter',-3106,3356,parameter_name='YardPlan',
                      texture=u.load_asset(api['DEST']+'/T_Flint_ORM'),
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    return dict(Yards=table,UseYards=api['scalar']('YardsEnabled',0.,3500))

def sample(position,vertex=False):
    guard='UseYards>.5 && Pack>=256.' if vertex else 'UseYards>.5'
    body="""
        float2 yardP=POSITION;
        int2 yardKey=int2(floor(yardP/32.))+int2(320,320);
        [branch] if (GUARD && all(yardKey>=0) && all(yardKey<int2(640,448)))
        {
            uint yardIndex=(uint)(yardKey.x+yardKey.y*640);
            float4 dirEntry=Yards.Load(int3(yardIndex&1023u,yardIndex>>10u,0));
            uint entry=(uint)(dirEntry.x+dirEntry.y*1024.+.5);
            uint workCount=(uint)(dirEntry.z+.5);
            float2 yardRel=yardP-float2(yardKey-int2(320,320))*32.;
            [loop] for(uint padIndex=0u;padIndex<workCount;padIndex++)
            {
                uint idx=entry+padIndex*2u;
                float4 pose=Yards.Load(int3(idx&1023u,idx>>10u,0));
                float4 box=Yards.Load(int3((idx+1u)&1023u,(idx+1u)>>10u,0));
                float2 u=yardRel-pose.xy;
                float2 localXY=float2(dot(u,pose.zw),dot(u,float2(-pose.w,pose.z)));
                float2 edgeXY=abs(localXY)-box.xy;
                float dist=length(max(edgeXY,0.))+min(max(edgeXY.x,edgeXY.y),0.);
                YARD_ACTION
            }
        }
    """
    if vertex:
        action="""
                float feather=min(.877,box.z*.423+.178);
                float irregular=.089*sin(yardP.x*3.39+yardP.y*5.34)+.061*sin(yardP.y*11.46-yardP.x*6.33);
                alive=min(alive,smoothstep(.095,.136+feather,dist+irregular));
        """
    else:
        action="""
                float grain=.149*sin(dot(yardP,float2(3.93,1.714)))+.088*sin(yardP.y*7.22-yardP.x*2.647);
                float wash=saturate((dist+grain)/max(.17,box.z));
                float edge=1.-smoothstep(.082,1.,wash);
                scraped=max(scraped,edge);
                packed=max(packed,(1.-smoothstep(-.48,.448,dist+grain))*saturate(box.z-.19));
                if(box.w>.01)
                {
                    float treadGap=abs(abs(localXY.y+.063*sin(localXY.x*.836))-box.w);
                    float tracks=1.-smoothstep(.121,.24,treadGap);
                    float pitch=localXY.x*6.43+sin(localXY.x*.52)*.186-2.11*treadGap;
                    float chevron=smoothstep(.326,.435,abs(frac(pitch)-.5));
                    ruts=max(ruts,edge*tracks*(.717+.281*chevron));
                }
        """
    return body.replace('POSITION',position).replace('GUARD',guard).replace('YARD_ACTION',action)

def survey(api,position):
    code='float scraped=0.,packed=0.,ruts=0.;'+sample('P.xy')+'return float3(scraped,packed,ruts);'
    return api['custom']('Service yards, footings and wheel treads',code,3219,x=-2114,
                         P=position,**inputs(api))
