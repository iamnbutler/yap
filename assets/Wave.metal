#include <metal_stdlib>
using namespace metal;
struct Scope {
    float2 size;
    float time, live, offset, meter, scale, energy;
    float levels[192];
    float marks[192];
};
vertex float4 scopeVertex(uint i [[vertex_id]]) {
    return float4(i==1?3.0:-1.0,i==2?3.0:-1.0,0,1);
}
float periodic(float a,float b){return a-round(a/b)*b;}
float line(float d,float s) {
    return 1.0-smoothstep(-.46,.46,abs(d)-s*.5);
}
float fill(float d,float scale){return saturate(.5-d*scale);}
float3 rgb(int v){return float3(v>>16,(v>>8)&255,v&255)/255.;}
float4 apertures(float2 p,bool right,constant Scope &u){
    float radius=length(p);
    if(radius<16.||radius>31.)return 0.;
    float start=right?17.:29.;
    float area=start*start+(right?1.:-1.)*min(u.time,600.)*.92;
    float phi=2.*45.*u.time/(sqrt(area)+start)-(right?.18:.15);
    float sector=M_PI_F*.25;
    float a=phi+round((atan2(p.y,p.x)-phi)/sector)*sector;
    float2 q=p-23.20*float2(cos(a),sin(a));
    float r=length(q);
    if(r>5.8)return 0.;
    float2 normal=q/max(.01,r);
    float3 nick=rgb(0xb0aeab);
    float3 light=rgb(0xfdf9ee);
    float key=dot(normal,normalize(float2(.60,.80)));
    float fillKey=dot(normal,normalize(float2(-.76,.18)));
    float3 alloy=nick*(.72+.48*key+.10*fillKey)+.42*light*pow(saturate(key),9.);
    float3 brushed=mix(alloy,light,pow(saturate(abs(normal.x)),16.)*.64);
    float3 well=mix(rgb(0x0c0b0b),rgb(0x242123),saturate(.35+q.y*.066+q.x*.025));
    float contact=saturate((4.40-length(q-float2(.47,.65)))*1.48);
    float3 cavity=well*(.42+.58*contact)+.07*nick*pow(saturate(key),4.)*smoothstep(3.1,4.3,r);
    float3 lip=mix(rgb(0x19181a),rgb(0x6a6864),.29+.25*key);
    float3 face=mix(brushed,lip,fill(r-4.44,u.scale));
    face=mix(face,cavity,fill(r-4.07,u.scale));
    float alpha=fill(r-4.93,u.scale);
    return float4(face*alpha,alpha);
}
float4 glass(float2 xy,constant Scope &u){
    if(xy.x<115.||xy.x>420.){
        bool right=xy.x>420.;
        return apertures(xy-float2(right?469.97:64.42,57.5),right,u);
    }
    if(xy.y<40.){
        float2 p=xy-float2(334.,22.5);
        int j=int(floor((p.x+.8)/4.));
        if(j<0||j>=18)return 0.;
        float2 q=abs(p-float2(1.1+4.*j,5.25))-float2(.65,4.8);
        float alpha=fill(length(max(q,0.))+min(max(q.x,q.y),0.)-.45,u.scale);
        float3 lit=j>=16?rgb(0xff793d):j>=13?rgb(0xf8bc6c):rgb(0xf1f1eb);
        return float4(mix(rgb(0x303538),lit,saturate(u.meter-j)*u.live)*alpha,alpha);
    }
    float2 p=xy-float2(128.,40.);
    if(p.x<0||p.x>=280.||p.y>=55.)return 0.;
    float x=clamp((p.x-1.)/276.,0.,1.);
    float3 amber=rgb(0xff963f);
    float pos=clamp(16.+x*175.-u.offset,0.,191.);
    int i=int(pos);
    float4 pixel=0.;
    if(p.y<42.){
        float amplitude=mix(u.levels[i],u.levels[min(i+1,191)],fract(pos));
        float taper=smoothstep(0.,.14,min(x,1.-x));
        float y=p.y-21.;
        float drive=taper*amplitude;
        float swing=(.76+16.75*amplitude)*taper;
        float ion=smoothstep(.025,.58,amplitude)*taper;
        float halo=0.,core=0.,bloom=0.;
        float2 key=float2(sin(x*13.+u.time*2.8),sin(x*6.84-u.time*1.9));
        for(int k=0;k<5;k++){
            float n=float(k);
            float phase=x*M_PI_F*(3.+n*.97)-u.time*(2.4+n*.7)+n*2.1;
            float curve=phase+.44*ion*key.x+.21*ion*sin(phase*1.35+key.y+n);
            float path=swing*(.88*sin(curve)+.12*sin(phase*.78+1.81*n+key.y));
            float depth=.5+.5*cos(curve*.8+n);
            float d=abs(y-path);
            float c=k==0?1.:k<3?.57+.24*depth:ion*(.28+.32*depth);
            float width=k==0?.62-.15*ion:.27+.095*depth;
            core+=saturate(.5+(width-d)*u.scale)*c;
            halo+=exp2(-d*.95)*c;
            bloom+=exp2(-d*.28)*c;
        }
        core=saturate(core);
        float response=.18+.82*sqrt(drive);
        float fade=1.-smoothstep(16.,21.,abs(y));
        float3 filament=mix(rgb(0x9dc2ff),rgb(0xeaf7ff),ion*.72);
        float3 light=filament*core+response*(float3(.11,.33,1.)*halo*.57+float3(.075,.115,.73)*bloom*(.108+.060*u.energy));
        light=clamp(light*fade,0.,1.);
        pixel=float4(light,max(light.r,max(light.g,light.b)));
    }else{
        float t=u.time-(1.-x)*3.5;
        float major=step(abs(periodic(t,1.)),.0625);
        float thick=line(periodic(t,.125)*276./3.5,.83);
        float ticks=thick*step(1.,p.y-42.)*step(p.y-42.,5.5+4.5*major);
        float3 c=mix(rgb(0x878687),rgb(0xf8efdc),major);
        if(u.marks[i]>.5 && p.y>52.){ticks=1.;c=amber;}
        pixel=float4(c*ticks,ticks);
    }
    float hand=line(p.x-277.,1.3)*smoothstep(.8,1.8,p.y)*smoothstep(-53.,-52.,-p.y);
    return mix(pixel,float4(amber,1.),hand);
}
fragment float4 scopeFragment(float4 pixel [[position]],constant Scope &u [[buffer(0)]]) {
    float2 xy=pixel.xy*float2(502.,106.)/u.size+float2(12,9);
    return glass(xy,u);
}
