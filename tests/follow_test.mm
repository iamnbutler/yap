#define main hiddenMain
#include "main.mm"
#undef main
int main(int argc,const char **argv){
    @autoreleasepool{
        if(argc!=3||!getenv("OPENAI_API_KEY"))return 1;
        testing=true;[NSApplication sharedApplication];
        if(!local::forTest(engine))return 20;
        follow::requested=true;
        if(!follow::readKey(false))return 2;
        auto now=[](){return CACurrentMediaTime();};
        double began=now(),ready=0,a0=0,r0=0;
        auto &link=follow::link;
        unsigned patched=0;
        for(int i=0;i<2;i++){
            auto file=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:@(argv[i+1])] error:nil];
            if(!file)return 10;
            auto b=[[AVAudioPCMBuffer alloc]initWithPCMFormat:file.processingFormat frameCapacity:file.length];
            if(![file readIntoBuffer:b error:nil])return 11;
            double rate=file.processingFormat.sampleRate;
            if(!i){
                if(!engine.start(rate))return 3;
                follow::begin(engine.session.gate.token);
            }else{
                engine.typed("Src/Hello.cpp");
                engine.feed(std::vector<float>(int(rate*.32),0.f));pump(.32);
            }
            size_t step=int(rate*.02);
            double t=now();
            for(size_t k=0;k<b.frameLength;k+=step)@autoreleasepool{
                size_t len=std::min<size_t>(step,b.frameLength-k);
                engine.feed({b.floatChannelData[0]+k,len});
                pump(std::max(.001,(k+len)/rate+t-now()));
                if(link.ready&&!ready)ready=now()-began;
                if(link.updates&&!r0)r0=now()-began;
                if(previews&&!a0)a0=now()-began;
                if(follow::failed){printf("transport failed after %.2f s\n",now()-began);return 4;}
                auto s=engine.session;
                auto transcript=s.output(false);
                for(auto &r:s.runs)r.follow.clear();
                patched+=transcript!=s.output(false);
                if(i&&transcript.find("Src/Hello.cpp")==string::npos)return 7;
            }
        }
        unsigned updates=link.updates;
        double end=now();
        engine.seal();
        while(engine.session.gate.phase==Drain&&now()-end<3)pump(.002);
        auto &s=engine.session;
        auto out=s.output();
        bool one=s.issue()&&!s.issue();
        bool typed=out.find("Src/Hello.cpp")!=string::npos;
        bool correct=out.find("Reforge")!=string::npos;
        bool two=s.runs.size()==3&&s.runs[0].complete&&!s.runs[1].follow.size()&&s.runs[2].follow.size();
        printf("connect=%0.fms local=%0.fms remote=%0.fms patches=%u changes=%u final=%0.fms correct=%d typed=%d two=%d status=%d\n",ready*1000,a0*1000,r0*1000,updates,patched,1000*(now()-end),correct,typed,two,one);
        auto before=out;
        follow::halt();
        pump(.7);
        return one&&correct&&patched&&updates&&typed&&two&&s.output()==before?0:12;
    }
}
