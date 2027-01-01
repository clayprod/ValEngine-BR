// Background pass for the Skins Range. World units are centimeters, as in level.cpp.
#pragma once

static constexpr char kRangeShader[] = R"(
cbuffer View : register(b0) {
    row_major float4x4 vp;
    float3 eye;
    float imageScale;
    float4 flash;
};
Texture2D picture : register(t0);
SamplerState linearClamp : register(s0);

struct Pixel { float4 pos : SV_Position; float3 ray : RAY; float2 uv : TEXCOORD0; };


Pixel vs(uint id : SV_VertexID) {
    Pixel p;
    p.uv = float2((id << 1) & 2, id & 2);
    float2 xy = p.uv * float2(2,-2) + float2(-1,1);
    p.pos = float4(xy,0,1);
    float3 right = vp[0].xyz, up = vp[1].xyz;
    p.ray = vp[3].xyz + xy.x * right / dot(right,right) + xy.y * up / dot(up,up);
    return p;
}

// Inverse of the game's display curve. WIC pixels are sampled in linear sRGB.
float3 untone(float3 y) {
    float3 q = max(.0205 - y, 0), low = .0270874 - q * .112864 / (.11625 - q);
    float3 high = .746832 * exp2(.451613 * (1.055 * pow(saturate(y), 1 / 2.4) - .055 - .886951) / (1 - .886951));
    return y > .746832 * 1.03 - .0074 ? high : y < .0205 ? low : (y + .0074) / 1.03;
}

// Open-air gallery high in the hills. All intersections are in world space so the
// lanes, backstop and raised platform stay put through movement, dash and zoom.
float hash(float2 p) {
    float3 q = frac(p.xyx * float3(.1031,.11369,.13787));
    q += dot(q, q.yzx + 19.19);
    return frac((q.x + q.y) * q.z);
}
float noise(float2 p) {
    float2 i = floor(p), f = frac(p);
    f = f*f*(3-2*f);
    return lerp(lerp(hash(i), hash(i+float2(1,0)), f.x),
                lerp(hash(i+float2(0,1)), hash(i+1), f.x), f.y);
}
float seam(float x, float period) { return abs(frac(x/period+.5)-.5)*period; }
float ink(float d, float halfWidth) {
    float aa = max(.5*fwidth(d), .025);
    return saturate((halfWidth-abs(d)) / (2*aa) + .5);
}
static const float3 gold = float3(.93,.46,.075), chalk = float3(.78,.76,.66), steel = float3(.048,.080,.098);

float3 horizon(float3 d) {
    d = normalize(d);
    float h = saturate(d.z*1.35);
    float3 sky = lerp(float3(.82,.88,.86), float3(.135,.435,.80), sqrt(h));
    float glow = saturate(dot(d,normalize(float3(-.72,.45,1))));
    sky += float3(.33,.22,.115)*(pow(glow,12)+3*pow(glow,900));
    float2 skyUV = d.xy / max(.06,d.z);
    float clouds = noise(skyUV*float2(1.9,1.3)+2) + .42*noise(skyUV*4.8) + .15*noise(skyUV*13);
    sky = lerp(sky, float3(1.06,1.02,.92), smoothstep(.93,1.15,clouds)*.56);
    // Successive ridges, with a different tree line each time the camera turns.
    float2 q = d.xy / max(.001,length(d.xy));
    float2 far = q*4 + eye.xy/13000;
    float peak = .115 + .33*noise(far) + .055*noise(4*far) + .024*noise(far*14);
    float slope = noise(far*19 + d.z*float2(31,-13))*.3 + noise(far*7 + d.z*14)*.7;
    float3 rock = lerp(float3(.175,.289,.38),float3(.48,.58,.64), slope);
    rock = lerp(rock,float3(.82,.865,.85), smoothstep(.449,.478,d.z+.068*slope+noise(far*35)*.022));
    sky = lerp(sky,rock,1-smoothstep(peak-.001,peak+.001,d.z));
    float near = .045+.16*noise(q*5.7+eye.xy/5500+9)+.032*noise(q*24);
    sky = lerp(sky,float3(.075,.19,.185)+.06*noise(q*29),1-smoothstep(near,near+.012,d.z));
    // Three staggered rows of pines, lit on the left. A position on the horizon is
    // continuous across the wrap because there is an integer number of trees per ring.
    float turn = atan2(q.y,q.x) * .15915494;
    [unroll] for (int layer=0; layer<3; ++layer) {
        float s = turn*(218-48*layer)+11.3*layer + dot(eye.xy,float2(-q.y,q.x))*.004;
        float seed = hash(float2(floor(s),layer+.23));
        float root = .109-.068*layer + .048*noise(q*8+layer);
        float z = (d.z-root)/(.065 + .07*seed + .018*layer);
        float x = frac(s)-.5 + (seed-.5)*.24;
        float width = (.56*max(0,1-z)+.03)*(.74+.29*frac(z*6+seed)+.07*sin(137*z));
        float3 pine = lerp(float3(.085,.20,.205),float3(.018,.064,.071),layer*.5);
        pine += float3(.047,.063,.029)*(seed+.50*step(x,0)+.17*frac(z*8));
        if (z<0) {
            float foliage=.5*noise(q*80+float2(29,83)*d.z)+.5*noise(q*192+float2(-89,207)*d.z);
            sky=lerp(pine,float3(.032,.096,.095),.75)*(.51+.84*foliage);
        }
        else if (z<1 && abs(x)<width) sky=pine;
    }
    return sky;
}

float3 ground(float2 p) {
    float ax = abs(p.y);
    float2 tile = floor(p/float2(200,160));
    float joint = min(seam(p.x,200),seam(p.y,160));
    float rough = noise(p*.026)*.05 + hash(tile)*.035 + noise(p*.27)*.026;
    float3 c = float3(.365,.335,.291) + rough;
    c *= 1-.39*ink(joint,.6);
    // Painted lane boundaries and distance ticks on the central rubber mat.
    float lane = seam(p.y-120,240);
    if (ax<670) {
        float3 mat = float3(.11,.155,.17)+rough*.44;
        mat *= 1 - .18*ink(seam(p.x,60), .65);
        mat = lerp(mat, chalk,ink(lane,1.2)*.65);
        float tick = seam(p.x,100);
        mat = lerp(mat, gold, ink(tick,1.1)*(lane<9 || (lane<19 && seam(p.x,500)<5)));
        mat = lerp(mat, chalk, ink(ax-626,1.1));
        mat = lerp(mat, gold, ink(ax-653,3));
        if (p.x>1330 || p.x< -550) mat *= .68;
        c = mat;
    }
    float stripe = max(ink(p.x-55,2),ink(p.x-68,1));
    c = lerp(c,gold,stripe*(ax<850));
    if (ax > 673 && ax < 694) c = steel*(1-.66*ink(seam(p.x,6),1.1));
    // Contact shadows at the backstop, the perimeter and underneath the platform.
    float edge = min(1600-ax,min(p.x+1000,2400-p.x));
    float pad = max(abs(p.x-1500)-130,ax-630);
    c *= 1-.48*exp(-max(0,edge)/58)-.38*exp(-max(0,pad)/16);
    float2 box = abs(float2(p.x-553,ax-540))-float2(73,103);
    float2 post = float2(seam(p.x-342,812),abs(ax-1030))-float2(47,50);
    float occlusion = min(length(max(0,box)),length(max(0,post)));
    return c * (.54 + .46 * smoothstep(0,58,occlusion));
}

// Painted numerals on the five bays.
float numberMark(float2 p, int n) {
    float a=abs(p.x), b=abs(p.y);
    float sides=ink(a-14,4.4)*step(b,28);
    float caps=ink(b-28,4.4)*step(a,18);
    float mid=ink(p.y,4.4)*step(a,18);
    if (n==0) return max(sides,caps);
    if (n==1) return ink(p.x,4.5)*step(b,32);
    if (n==4) return max(mid,sides*(p.x>0 || p.y>0));
    bool side = n==2 ? p.y*p.x>0 : n==3 ? p.x>0 : p.y*p.x<0;
    return max(max(caps,mid),sides*side);
}

float3 wall(float u, float z, bool front) {
    float au = abs(u);
    float2 g = float2(u,z);
    float dust = .025*noise(g*.03)+.022*noise(g*.16);
    float3 c = float3(.68,.46,.29) + dust;
    if (z<85) c = steel + dust;
    if (z>650) {
        float2 tile = float2(seam(u,96),seam(z-650,80));
        c = float3(.11,.23,.27) + .21*frac((z-650)/165) + dust;
        if (min(tile.x,tile.y)<5 || z>817) c=steel;
        if (abs(z-842)<8) c=gold;
    } else if (front && au<960) {
        int n = int(floor(u/384+2.5)) + 1;
        float x = u - (n-3)*384;
        float outer = length(float2(x,max(z-405,0)));
        if (outer < 180) c=float3(.83,.675,.46);
        if (outer < 164) {
            c = float3(.103,.158,.17) + dust;
            c *= .90 + .1*step(1.7,seam(z,20));
            if(z<300) c=lerp(c,float3(.063,.093,.10),.54);
            float rim = ink(outer-149,2.1);
            c=lerp(c, gold, rim*.68);
            // Slotted steel backstop, small lamps and a pair of alignment marks.
            if (z<240 && abs(x)<125) c *= 1-.27*ink(seam(x,12),2);
            if (abs(z-280)<3 && abs(x)<120) c = steel*.5;
            if (abs(x)>114 && abs(x)<121 && z>100 && z<224) c=gold;
            if (abs(z-503)<5 && abs(x)<50) c=float3(1.6,1.3,.85);
            float digit=max(numberMark(float2(x+24,z-398),0),numberMark(float2(x-24,z-398),n));
            c=lerp(c,chalk,digit);
            c*= .61+.39*smoothstep(0,43,161-outer);
        }
        if (outer>=164 && outer<180 && z>405) c*=1-.49*ink(seam(atan2(z-405,x),.19635),.006);
        if (z<38) c=steel*.48;
    } else {
        float panel = seam(u,384);
        if (z>50 && z<518) {
            c=float3(.48,.215,.106)+dust;
            c*=1-.23*ink(seam(z,24),1.1);
            if (panel<12) c=steel;
            if (panel>174) c=steel*.8;
            if (z>430 && abs(panel-98)<56) c=lerp(c,chalk,ink(z-470,3));
        }
    }
    if (abs(z-615)<11 || z>855) c=steel;
    if (abs(z-643)<4) c=chalk;
    return c * (.59+.41*smoothstep(0,95,z));
}

float4 ps(Pixel p) : SV_Target {
    [branch] if (imageScale > 0) {
        float2 crop = min(1, float2(imageScale, 1 / imageScale));
        float4 texel = picture.SampleLevel(linearClamp, (p.uv - .5) * crop + .5, 0);
        return float4(untone(texel.rgb) * texel.a, 1);
    }
    return float4(horizon(p.ray), 1);
}
)" R"(
// Mirrors AlpineSolid in game/maps/alpine_range.h. One instanced draw for all
// solid surfaces, sharing the same vertices for camera and sunlight.
struct Solid { float3 lo, hi; uint finish, surface; };
StructuredBuffer<Solid> solids : register(t0);
Texture2D<float> shadowMap : register(t1);
SamplerComparisonState shadowTest : register(s1);
static const float2 quad[6] = {{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
static const float3 sun = float3(-.72,.45,1);

struct Surface {
    float4 pos : SV_Position;
    float3 world : WORLD;
    nointerpolation float3 normal : NORMAL;
    nointerpolation float3 halfSize : SIZE;
    float3 local : LOCAL;
    nointerpolation uint kind : MATERIAL;
};
float3 pointOnBox(Solid s, uint i) {
    uint axis=i/12;
    float side=(i/6)%2;
    float2 uv=quad[i%6];
    float3 v=axis==0 ? float3(side,uv) : axis==1 ? float3(uv.x,side,uv.y) : float3(uv,side);
    return lerp(s.lo,s.hi,v);
}

Surface vsRoom(uint i:SV_VertexID, uint instance:SV_InstanceID) {
    Solid s=solids[instance];
    uint axis=i/12;
    Surface o;
    o.world=pointOnBox(s,i);
    o.pos=mul(vp,float4(o.world,1));
    o.normal=float3(axis==0,axis==1,axis==2)*((i/6)%2==0 ? -1 : 1);
    o.kind=s.finish;
    o.halfSize=(s.hi-s.lo)*.5;
    o.local=o.world-(s.hi+s.lo)*.5;
    return o;
}

// Project along the sun onto the plane of the range. Higher surfaces win.
float3 lightCoord(float3 p) {
    return float3((p.xy-p.z*sun.xy-float2(950,0))/4608+.5, (p.z+64)/1024);
}
float4 vsLight(uint i:SV_VertexID, uint instance:SV_InstanceID) : SV_Position {
    float3 q=lightCoord(pointOnBox(solids[instance],i));
    return float4(q.xy*float2(2,-2)+float2(-1,1),q.z,1);
}
float sunlight(float3 p, float3 n) {
    float3 q=lightCoord(p+3.4*n);
    float lit=0;
    [unroll] for(int j=0;j<4;j++) {
        float2 off=(quad[j==3 ? 5 : j]-.5)/2048;
        lit+=shadowMap.SampleCmpLevelZero(shadowTest,q.xy+off,q.z+.002);
    }
    return lit*.25;
}

float3 target(float2 board) {
    float r=length(board);
    float3 c=steel;
    if (r<103) c=chalk;
    if (r<72) c=steel;
    if (r<46) c=chalk;
    if (r<24) c=float3(.94,.117,.034);
    return lerp(c,steel,ink(r-89,2));
}
float3 crate(float2 uv, float2 halfExtent, float d) {
    float2 b=halfExtent-abs(uv);
    float grain=noise(uv*float2(.009,.17));
    float3 wood=float3(.535,.263,.093)*(.71+.34*grain+.15*noise(uv*.047));
    wood*=1-.39*ink(seam(uv.y,18),.7);
    float band=abs(b.x-16);
    if (band<4.2 || d<8) {
        float3 metal=steel*(.90+.3*noise(uv*.13));
        if (min(abs(band-4),abs(d-7))<.8) metal*=1.8;
        if (length(b-4)<1.9) metal=chalk*.48;
        return metal;
    }
    float diag=abs(abs(uv.y)-abs(uv.x)*halfExtent.y/halfExtent.x);
    if (diag<8) wood=lerp(wood,float3(.22,.094,.035),.53);
    // Stenciled chevrons, handle and a small parts label.
    if (abs(uv.x)<24 && abs(uv.y)<17) {
        wood=steel*.83;
        if (abs(abs(uv.x)-13)<4 && abs(uv.y-.64*(13-abs(uv.x)))<5) wood=gold;
        if (abs(uv.x)<9 && abs(uv.y+1)<3) wood=steel*.16;
    }
    if (uv.x>0 && b.x>26 && b.x<49 && uv.y<0 && b.y>14 && b.y<26)
        wood=(b.y<22 && seam(uv.x,2)<.55) ? steel : chalk;
    return wood*smoothstep(3,14,d);
}

float4 psRoom(Surface s) : SV_Target {
    float3 p=s.world, n=s.normal;
    float2 uv=abs(n.x)>.5 ? s.local.yz : abs(n.y)>.5 ? s.local.xz : s.local.xy;
    float2 size=abs(n.x)>.5 ? s.halfSize.yz : abs(n.y)>.5 ? s.halfSize.xz : s.halfSize.xy;
    float2 edges=size-abs(uv);
    float edge=min(edges.x,edges.y);
    float dust=noise(uv*.08);
    float3 c=steel;
    float gloss=.025;
    [branch] if(s.kind==0) {
        c=ground(p.xy);
    } else if(s.kind==1) {
        c=wall(p.y,p.z,p.x>0);
    } else if(s.kind==2) {
        c=steel*(.74+.28*dust);
        if (edges.y<18) c=gold*.87;
        if (edges.y<4 || seam(p.x,250)<4) c=steel*.58;
    } else if(s.kind==3) {
        if (n.z>.5) {
            c=steel*(1.9+.3*noise(p.xy*.12));
            if (abs(edge-9)<3 || seam(p.y-120,240)<2) c=gold;
            float2 spot=float2((p.x-1510)/42,seam(p.y,240)/49);
            c*=1-.56*exp(-dot(spot,spot));
        } else if (abs(p.z-6)<3 && frac((p.y+p.z)/35)<.48) c=gold*.68;
    } else if(s.kind==4 || s.kind==9) {
        float2 cut=size.x>size.y ? uv.xy : uv.yx;
        float fiber=.50*noise(cut*float2(.013,.18))+.5*noise(cut*float2(.008,.045));
        c=float3(.385,.141,.048)*(.65+.7*fiber);
        if (s.kind==9) {
            c*=1.25-.35*ink(seam(p.x+212,16),.65);
            if (s.local.x>s.halfSize.x-6 && s.local.z>s.halfSize.z-5) c=gold;
            if (s.local.z<s.halfSize.z-6) c=steel;
        } else if (edge<2) c*=.64;
    } else if(s.kind==5) {
        c*=.8+.28*dust;
        if (edge<2) c*=1.9;
        if (min(size.x,size.y)>16 && length(abs(edges-8))<2.8) c=chalk*.38;
        gloss=.12;
    } else if(s.kind==6) {
        c=float3(.86,.206,.04)*(.79+.19*dust);
        if (edge<1.6) c=steel;
    } else if(s.kind==7) {
        return float4(2.2,1.65,.935,1);
    } else if(s.kind==8) {
        c=crate(uv,size,edge);
    } else if(s.kind==10) {
        c=float3(.55,.48,.385)*(.84+.19*dust+.09*noise(uv*.4));
        if(uv.y>0 && edges.y<16) c=edges.y<7 ? steel : gold;
        if(uv.y<0 && edges.y<14) c=steel;
    } else if(s.kind==11 && abs(n.x)>.5) {
        c=target(uv);
        float pulse=p.y<0 ? flash.x : flash.y;
        if (abs(length(uv)-96)<8 || edge<5)
            return float4(lerp(c*.58,float3(.10,2.1,1.05),saturate(pulse*1.8)),1);
    }
    float3 view=normalize(eye-p);
    float3 l=normalize(sun);
    float facing=saturate(dot(n,l));
    float lit=sunlight(p,n);
    float rim=1-saturate(dot(n,view));
    float shine=pow(saturate(dot(n,normalize(view+l))),32);
    float ao=(.78+.22*saturate(p.z/54))*(.84+.16*smoothstep(0,6,edge));
    if(n.z>.5) ao=1;
    float3 skylight=float3(.52,.63,.79)*(.69+.26*n.z-.07*n.x);
    float3 bounce=float3(.145,.097,.063)*(1-n.z);
    float3 rgb=c*(skylight+bounce+float3(.91,.76,.53)*facing*lit)*ao;
    rgb+=gloss*(.31*rim*rim+3*shine*lit);
    float haze=saturate(length(eye-p)*.000021-.015);
    return float4(lerp(rgb,float3(.49,.61,.695),haze),1);
}
)";
