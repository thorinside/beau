#pragma once
#include <cmath>
#include <cstdint>

namespace beau {
constexpr float fs=48000.f, pi=3.141592654f;
inline float bound(float x,float lo,float hi) {return x<lo?lo:x>hi?hi:x;}
inline float smooth(float x) {x=bound(x,0,1); return x*x*(3-2*x);}
inline float mix(float a,float b,float f) {return a+f*(b-a);}

struct Plane {float m,b;};
struct Convex {
    int count;
    Plane planes[24];
    float operator()(float x) const {
        float y=-100;
        for(int i=0;i<count;i++) {
            float a=x*planes[i].m+planes[i].b;
            if(a>y) y=a;
        }
        return y;
    }
};
struct Model {
    Convex up,down;
    float observation[2][6];
    float gain[18],attack[4];
    float wave(float x) const {return up(x)-down(x);}
};

struct Pole {float a,b,now[4],last[4];};
inline constexpr Pole poles[]={
#include "body.inc"
};
struct Body {
    struct Memory {float y1,y2;};
    Memory state[sizeof(poles)/sizeof(Pole)]{};
    float velocity=0;
    float step(float incident,int reg) {
        float sound=0,v=0;
        for(unsigned i=0;i<sizeof(poles)/sizeof(Pole);i++) {
            auto p=poles+i;
            auto &s=state[i];
            float y=incident+p->a*s.y1+p->b*s.y2;
            sound+=p->now[reg]*y+p->last[reg]*s.y1;
            v+=p->now[reg+1]*y+p->last[reg+1]*s.y1;
            s.y2=s.y1;
            s.y1=y;
        }
        velocity=v;
        return sound;
    }
};

// Advance the hand at 3 kHz. Completed estimates remain pending for 50 ms.
struct Hand {
    float drag=0,slips=0,normal=0,resistance=0,excess=0,nextR=0,nextE=0;
    float intent=0,velocity=0,pressure=0,travel=0;
    int tick=0;
    void step(const Model& net,float time,float left,float amount,float hz,float beta,
              float& speed,float& load,float bridge) {
        float reach=smooth((time+left-.6f)/1.6f);
        float shift=-.22f*smooth((travel-.065f)/.075f)+.39f*smooth((travel-.155f)/.078f)
                     -.26f*smooth((travel-.285f)/.132f);
        float goal=bound(reach*shift-.38f*(resistance-.32f)+.72f*excess,-.26f,.26f);
        intent+=(goal-intent)/180;
        velocity+=(intent-velocity)/249;
        pressure+=(bound(.32f*velocity-.55f*excess,-.085f,.085f)-pressure)/345;
        float active=amount*smooth((time-.15f)/.085f)*smooth((left-.05f)/.13f);
        speed*=1+active*velocity;
        load*=1+active*pressure;
        travel+=speed/3000;
        if(tick>=150) {
            float x[]={1,beta*10-1,load-.55f,speed-.14f,hz/180-1,float(time<.15f)};
            float y[2]={};
            for(int i=0;i<2;i++)
                for(int j=0;j<6;j++) y[i]+=net.observation[i][j]*x[j];
            slips+=bound(y[0],-beta,1-beta);
            drag+=load*bound(y[1]+bridge,-1,1);
            normal+=load;
            if(tick%150==149) {
                resistance=nextR;
                excess=nextE;
                nextR=drag/(normal+1e-8f);
                nextE=bound(slips/150-.04f,-.2f,.2f);
                slips=drag=normal=0;
            }
        }
        tick++;
    }
};

struct Controls {
    float hz,level,beta,speed,weight,seconds,player;
    bool join;
    float vibrato=1;
};
struct Voice {
    Body body;
    Hand hand;
    float delay[1024]{};
    int index=0,frame=0,event=0,dir=-1,reg=2;
    float phase=0,vib=0,period=320,amp=0,rough=0,dc=0,noise=0;
    float flutter=0,lastWave=0,smoothNoise=0,lastLoad=0,lastBeta=.106f,carryLoad=0,carryBeta=.106f;
    float dp=0,da=0,dr=0,db=0,prevHz=0;
    bool connected=false;
    uint32_t rng=314159;
    void start(bool joined) {
        connected=joined;
        carryLoad=lastLoad;
        carryBeta=lastBeta;
        frame=0;
        dir=-dir;
        hand={};
        event++;
    }
    void update(const Model& net,const Controls& c) {
        float t=(frame+8)/fs,left=c.seconds-t,x=bound(t/c.seconds,0,1);
        float phrase=std::sin(2.1f*(event-1));
        float swell=std::sin(pi*x);
        float catchTime=(.014f+.002f*phrase)*170/c.hz;
        float bow=smooth(t/catchTime)*smooth(left/(c.join?.023f:.034f));
        float press=(connected?.52f+.48f*smooth(t/.023f):smooth(t/.006f))*
                    (c.join?1-.48f*smooth(1-left/.028f):smooth(left/.023f));
        float vibrato=smooth((t-.105f)/.23f)*smooth(left/.08f);
        vib+=(5.05f+.37f*std::sin(3*t+event-1))/3000;
        if(vib>=1) vib-=1;
        float cents=(c.hz<100?0:c.vibrato*vibrato*(13+3*phrase)*std::sin(2*pi*vib))
                    -(connected?0:6*(1-smooth(t/.077f)));
        float target=fs/c.hz*(1-.000577623f*cents);
        float speed=c.level*c.speed*bow*(.83f+.17f*swell+.035f*std::sin(2*pi*x+event-1));
        float load=c.level*c.weight*press*(1+.14f*std::exp(-t/.043f)-.13f*x);
        float beta=c.beta*(1-.055f*swell+.022f*dir*(x-.5f));
        if(c.seconds>2) {
            speed*=.69f+.45f*swell;
            load*=.68f*(1-.1f*(1-smooth(t/.095f)))+.5f*smooth(x/.56f)-.46f*smooth((x-.65f)/.35f);
            beta*=1.13f-.25f*smooth(x/.65f)+.19f*smooth((x-.65f)/.35f);
        }
        if(connected) {
            beta=mix(carryBeta,beta,smooth(t/.045f));
            load=mix(carryLoad,load,smooth(t/.045f));
        }
        lastBeta=beta;
        lastLoad=load;
        float player=c.seconds<=.3f?0:c.player*(.5f+.5f*smooth((c.seconds-1.5f)/1.5f));
        hand.step(net,t,left,player,c.hz,beta,speed,load,dir*body.velocity);
        if(c.level>0) reg=c.hz<140?0:2;
        if(!frame && prevHz!=c.hz) {
            period=target;
            prevHz=c.hz;
        }
        float key=bound(69+12*std::log2(c.hz/440)-43,0,17);
        int k=int(bound(key,0,16));
        float scale=mix(net.gain[k],net.gain[k+1],key-k);
        const float *env=net.attack+(c.seconds>2?2:0);
        float catchGain=mix(env[0],env[1],smooth((t-.03f)/.13f));
        float a=dir*scale*speed/beta*mix(catchGain,1,smooth((t-.15f)/.18f));
        float scratch=(1-smooth(t/.08f))+(1-smooth(left/.04f));
        float r=load*(.32f+.92f*scratch);
        float bias=dir*load*(reg?.43f:.32f);
        dp=(target-period)/16;
        da=(a-amp)/16;
        dr=(r-rough)/16;
        db=(bias-dc)/16;
    }
    float sample(const Model& net,const Controls& c) {
        if(!(frame&15)) update(net,c);
        frame++;
        period+=dp;
        amp+=da;
        rough+=dr;
        dc+=db;
        phase+=1/period;
        if(phase>=1) phase-=1;
        rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
        float white=float(int32_t(rng))*(1.f/2147483648.f);
        smoothNoise+=.24f*(white-smoothNoise);
        noise+=.5f*(smoothNoise-noise);
        int n=int(period);
        float back=mix(delay[(index-n)&1023],delay[(index-n-1)&1023],period-n);
        // Small phase disturbance and a sharper corner as the bow nears the bridge.
        flutter+=.08f*(noise-flutter);
        float ph=phase+flutter*(.005f+.030f*rough);
        if(ph>=1) ph-=1;
        if(ph<0) ph+=1;
        float wave=net.wave(ph);
        float drive=amp*(wave+bound(1.3f-6*lastBeta,.25f,.9f)*(wave-lastWave))
                   +dc+rough*(smoothNoise-noise+.24f*white);
        lastWave=wave;
        float in=.66f*drive+.34f*back;
        float y=body.step(in,reg);
        delay[index]=bound(in-body.velocity,-2,2);
        index=(index+1)&1023;
        return y*.63095734f;
    }
};
}
