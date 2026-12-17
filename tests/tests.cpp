#include "engine.hpp"
#include "voice.hpp"
#include "option.hpp"
#include "ingress.hpp"
#include <thread>
#include "motion.hpp"
#include <cassert>
#include <cstdio>
#include <random>
using namespace yap;
static int streams=0;
extern "C" void *speech_begin(uint64_t,int,double,bool){streams++;return new int(0);}
extern "C" void speech_push(void *p,const float*,int n){assert(n>0);*static_cast<int*>(p)+=n;}
extern "C" void speech_end(void *,bool){}
extern "C" void speech_drop(void *p){delete static_cast<int*>(p);--streams;}
static void assess(){
    using namespace voice;
    assert(tokens("Use C++, C, C#. We’re testing.")==std::vector<string>({"use","c++","c","c#","were","testing"}));
    assert(errors(tokens("Keep C++"),tokens("Keep C"))==1);
    assert(errors(tokens("Please do not go"),tokens("Please do go"))==1);
    assert(errors(tokens("two"),tokens("one two three"))==2);
    assert(errors(tokens("Go ahead"),tokens(""))==2);
    assert(!exactTerm("Use C++","C")&&exactTerm("Use C++.","C++")&&!exactTerm("AppKit2","AppKit"));
    for(int hz:{8000,16000,22050,44100,48000,96000,384000}){
        Tape t;t.reset(hz);
        auto step=[&](float y){
            std::vector<float> samples(t.width,y);
            t.feed(samples,[](auto,bool){});
        };
        for(float volume:{.00005f,.0009f,.7f})for(int begin:{0,1,3,4,6,23,66}){
            t.reset(hz);
            for(int k=0;k<100;k++)step((k>=begin&&k<begin+25?1.f:.02f)*volume);
            assert(opening(t)==(begin<4?Early:Later));
        }
        t.reset(hz);
        for(int i=0;i<100;i++)step(i==0?1.f:.0001f);
        assert(opening(t)==Unknown);
        t.reset(hz);
        for(int k=0;k<240;k++)step(k==0?1.f:k==1?.8f:(k>=30&&k<90?.0006f:0.f));
        assert(opening(t)==Later);
        for(int k=240;k<384;k++)step(.7f);
        assert(opening(t)==Later);
        step(0);
        assert(opening(t)==Unknown);
    }
    for(unsigned chunk:{139,640,16000,33666,38400,96000}){
        Tape a,b;a.reset(16000);b.reset(16000);
        std::vector<float> x(96000);
        for(unsigned j=1600;j<16000;++j)x[j]=.01f;
        std::vector<size_t> split,whole;
        unsigned band=0;
        for(size_t start=0;start<x.size();start+=chunk){
            auto v=std::span<const float>(x).subspan(start,std::min<size_t>(chunk,x.size()-start));
            b.feed(v,[&](auto s,bool){whole.push_back(s.size());});
            auto ready=voice::readOpening(a,v,band,[&](auto buffer){
                a.feed(buffer,[&](auto s,bool){split.push_back(s.size());});
                return a.frames==38400;
            });
            assert(ready==(start<38400&&start+v.size()>=38400));
        }
        assert(band==Later&&a.frames==x.size()&&split==whole);
    }
    Tape proof;proof.bins=100;
    assert(opening(proof)==Unknown);
    for(auto &b:proof.bars)b.rms=1;
    assert(opening(proof)==Unknown);
    proof.bins=29;
    for(int j=0;j<5;j++)proof.bars[j].rms=0;
    assert(opening(proof)==Unknown);
    proof.bins=30;
    assert(opening(proof)==Later);
    for(float v:{NAN,INFINITY,-.1f}){
        proof.bars[0].rms=v;
        assert(opening(proof)==Unknown);
    }
    puts("Early sound, later sound, single impulses, low contrast and missing evidence across seven input rates passed");
    Study x;
    std::vector<string_view> seen;
    for(auto &p:list){
        assert(!tokens(p.text).empty()&&p.text.size()<120);
        assert(p.term.empty()||exactTerm(p.text,p.term));
        assert(std::find(seen.begin(),seen.end(),p.text)==seen.end());seen.push_back(p.text);
    }
    for(unsigned n=0;n<50;++n){
        x.rows[n]={State::Read,{1,11,4,2,1,1,0,0,1,1}};
        assert(x.label(n,true)&&!x.measured(n)&&x.label(n,false)&&x.measured(n));
    }
    assert(x.total().reads==50&&x.total().words==550&&x.total().delivered==50);
    assert(x.total(-1,1).reads==10&&x.total(-1,0).reads==40);
    assert(x.total(3).base==40&&x.total(4).named==10);
    assert(x.label(33,true)&&x.total(3).reads==9&&x.total().words==539);
    assert(!x.label(50,false)&&!x.measured(50));
    Session s;
    assert(s.start());s.edit("Skip typed input",0);x.receive(4,s,"Skip typed input");
    assert(x.rows[4].state==State::Edited&&!x.label(4,false));
    puts("50 independent prompts, exclusions, holdouts, punctuation, exact targets and word costs passed");
}
static void productSpaces(){
    auto &book=standardDictionary();
    string intro="Open the latest build of ";
    unsigned pairs=0;
    for(string x:{"Yap","GitHub","Xcode","AppKit","OpenAI","MyGo"})for(string y:{"Hive","Reforge","Claude","SwiftUI","Codex","GitHub"}){
        if(x==y)continue;
        string folded=y;
        for(auto &z:folded)z=lower(z);
        string clue=intro+x+" in",want=clue+" "+y;
        for(string raw:{intro+x+"in "+y,intro+x+"in"+folded}){
            for(string support:{clue,want}){
                auto check=raw;
                book.separate(check,support,false);assert(check==raw);
                book.separate(check,support,true);assert(check==want);
                book.separate(check,support,true);assert(check==want);
                Session s;assert(s.start());auto t=s.gate.token;
                assert(s.voice(0)==0&&s.hear(t,0,raw,"",false));
                assert(s.assist(t,0,1,support,false)&&s.output(false)==raw);
                assert(s.closeVoice()==0&&s.apply(Seal,t)&&s.hear(t,0,raw,"",true));
                assert(s.output()==want+".");
                assert(s.issue()&&!s.assist(t,0,2,raw,true)&&s.output()==want+".");
                ++pairs;
            }
            for(string support:{intro+x+" and "+y,intro+x,intro+x+" in 5",intro+x+" inside",intro+x+" in /tmp",intro+"not "+x+" in",intro+"\""+x+" in\"",intro+x+"-in"}){
                auto check=raw;
                book.separate(check,support,true);
                assert(check==raw);
            }
        }
    }
    string clue=intro+"Yap in Hive",raw=intro+"Yapin Hive";
    for(string ending:{"YapInHive","YapinHive","Yapin_Hive","Yapin-Hive","yapinhive","Yapin Hive.hpp","Yapin 5","Yapin Hyde","Yapin Hive/README","Yapin Hive#3","'Yapin Hive'","\"Yapin Hive\"","Yapin Hive literally","Yapin Hive verbatim","app in Hive","Yapin Hive as a variable"}){
        string sample=intro+ending;
        book.separate(sample,clue,true);assert(sample==intro+ending);
    }
    Dictionary override;
    assert(!override.parse("Yapin Hive\n"));
    auto literal=raw;
    override.separate(literal,clue,true);assert(literal==raw);
    Session s;assert(s.start());auto t=s.gate.token;
    assert(s.voice(0)==0&&s.hear(t,0,raw,"",false)&&s.assist(t,0,1,clue,false));
    assert(s.replace(t,0,4,"Check")&&s.closeVoice()==0&&s.apply(Seal,t)&&s.hear(t,0,raw,"",true));
    assert(s.output()=="Check"+raw.substr(4)+".");
    std::printf("%u agreed product phrases, no draft edits, disagreement, paths and explicit names passed\n",pairs);
}
static void wordUses(){
    auto p=std::make_shared<Dictionary>();
    assert(!p->parse("README\niPhone\nHomebrew\nCopilot\nCloudflare\n"));
    auto &d=*p;
    unsigned checked=0;
    auto check=[&](string input,string expected){
        assert(d.format(input)==expected&&d.format(expected)==expected);
        assert(d.format(input,"",true,false)==input);
        auto quoted="In the editor write \""+input+"\" today";
        assert(d.format(quoted)==quoted);
        ++checked;
    };
    for(string left:{"Read me","Please read me","The editor should read me","Can you read me","I had her read me"})
        for(string right:{" a story"," the last line"," my file"," a message from GitHub"," the release notes"})
            check(left+right,left+right);
    for(string left:{"When I phone","If I phone","I phone","I open the app and I phone","Who do I phone"})
        for(string right:{" home"," the office"," for help"," the editor"})check(left+right,left+right);
    for(string term:{"read me","i phone"}){
        for(string noun:{"my","your","the","our","their","its"}){
            string text="Look at "+noun+" ";
            check(text+term,text+(term=="i phone"?"iPhone":"README"));
        }
    }
    for(string s:{"The copilot landed the plane","The plane was late and the copilot opened the editor",
        "My co pilot checked the code on the tablet","This home brew project needs another week",
        "There is a glass of home brew on my Mac","The settings screen shows a photo of home brew",
        "The site has a photo of a cloud flare","Ask the app to read me the file",
        "Keep the literal words read me in the editor","Open src/readme.md in the editor"})check(s,s);
    check("Please read me the read me file","Please read me the README file");
    check("I phone support on my I phone","I phone support on my iPhone");
    check("Use the I phone and I phone the office","Use the iPhone and I phone the office");
    check("The copilot used GitHub copilot to write code","The copilot used GitHub Copilot to write code");
    check("Turn on co pilot in the editor","Turn on Copilot in the editor");
    check("Install homebrew and put away the home brew","Install Homebrew and put away the home brew");
    check("Update the cloud flare DNS settings","Update the Cloudflare DNS settings");
    Session s;s.dictionary=p;assert(s.start());auto t=s.gate.token;
    assert(s.voice(0)==0&&s.hear(t,0,"Can you read me the read me for this project","",false));
    assert(s.output(false)=="Can you read me the README for this project");
    assert(s.replace(t,8,15,"show me")&&s.closeVoice()==0&&s.apply(Seal,t));
    assert(s.hear(t,0,"Can you read me the read me for that project","",true));
    assert(s.output()=="Can you show me the README for that project.");
    Dictionary own;
    assert(!own.parse("read me => README\n"));
    assert(own.format("Please read me another line")=="Please README another line");
    assert(own.format("Open the literal phrase read me now")=="Open the literal phrase read me now");
    assert(own.format("Can you read me a story","",true,false)=="Can you read me a story");
    std::printf("%u technical and everyday uses, quotations, edits and explicit aliases passed\n",checked);
}
static void lexiconTests(){
    Dictionary d;
    assert(!d.parse("# a comment\nPineDesk\nnorth star studio => Northstar\nOrbitKit\nÉclair\nK66\n"));
    assert(d.personal==5);
    std::vector<std::pair<string,string>> cases={
        {"Use north star studio with pine desk instead of orbit kit.","Use Northstar with PineDesk instead of OrbitKit."},
        {"Take it to northstar studio now","Take it to northstar studio now"},
        {"Use c plus plus with core audio on MAC OS","Use C++ with Core Audio on macOS"},
        {"Call open a i from the app kit code","Call OpenAI from the AppKit code"},
        {"Use metal for the shader in our app","Use Metal for the shader in our app"},
        {"Use the metal frame with this window and include the shader","Use the metal frame with this window and include the shader"},
        {"The hive in the orchard needs a window","The hive in the orchard needs a window"},
        {"Keep the swift bird in the app window","Keep the swift bird in the app window"},
        {"Edit src/pinedesk.cpp in this project","Edit src/pinedesk.cpp in this project"},
        {"Remember the branch called git-hub","Remember the branch called git-hub"},
        {"No de JS today","No de JS today"},
        {"Try the open API on the server","Try the open API on the server"},
        {"Do not change k66 into k67","Do not change K66 into k67"},
        {"The new build of yap is on reforge","The new build of Yap is on Reforge"},
        {"Keep the variable named pinedesk here","Keep the variable named pinedesk here"},
        {"Let the dog yap on the recording","Let the dog yap on the recording"}
    };
    for(string quote:{"\"","\x60","'","“"}){
        string close=quote=="“"?"”":quote;
        auto head="The app keeps "+quote+"the original git hub name inside"+close;
        auto other="The app keeps "+quote+"the original GitHub name inside"+close;
        assert(d.format(head+" while opening git hub today")==head+" while opening GitHub today");
        assert(blend(head+" while opening git hub today",other+" while opening GitHub today",true)==head+" while opening GitHub today");
    }
    for(auto &[a,b]:cases){
        auto got=d.format(a);
        if(got!=b)std::fprintf(stderr,"dictionary check %s => %s\n",a.c_str(),got.c_str());
        assert(got==b&&d.format(b)==b&&d.format(a,"",true,false)==a);
    }
    for(auto malformed:{"# comment\nA => AppKit","no way => Norway","two keys => Keys","33","hello!","PineDesk\nPineDesk => Another",
        "C# => C++","C++ => C#","never => Never","apple 22 => Apple 21","OpenAI => OpenGL","abc => ","a\tb","a -> b","bad\n=invalid",
        "keeps => do not","no => Yes","-> Mon","mono => evil/path","Any => No","a7 => b9","3/4","http://name.org"}){
        assert(d.parse(malformed)>0&&d.personal==5&&d.format("orbit kit")=="OrbitKit");
    }
    assert(d.parse(string(65537,'a')));
    assert(d.format("Use C for the code","Use C++ for the code")=="Use C++ for the code");
    assert(d.format("Use C for the code","Use C++ for the code",false)=="Use C for the code");
    assert(d.format("Use C and C in the app","Use C++ and C in the app")=="Use C++ and C in the app");
    assert(d.format("Use C and C in the app","Use C++ in the app")=="Use C and C in the app");
    assert(d.format("Use C for the code","Use C+ for the code")=="Use C for the code");
    assert(d.format("Use C# for the code","Use C++ for the code")=="Use C# for the code");
    assert(d.format("Use C for the code","We found C++ in the manual")=="Use C for the code");
    assert(d.format("Use C for the code","Use C plus plus for the code")=="Use C++ for the code");
    assert(d.format("Use C?? for the code","Use C+ plus for the code")=="Use C++ for the code");
    assert(d.format("Set the letter C on the page","Set the letter C++ on the page")=="Set the letter C on the page");
    assert(d.format("Use C plus another C for the code")=="Use C plus another C for the code");
    Session s;
    s.dictionary=std::make_shared<Dictionary>(d);
    assert(s.start());
    auto t=s.gate.token;
    s.edit("orbit kit",0);
    auto i=s.voice(1);
    assert(s.hear(t,i,"for orbit kit with the app kit view","",false));
    assert(s.output(false)=="orbit kit for OrbitKit with the AppKit view");
    assert(s.replace(t,14,22,"orbit kit"));
    assert(s.hear(t,i,"for orbit kit with the app kit view today","",true));
    assert(s.output()=="orbit kit for orbit kit with the AppKit view today.");
    std::mt19937 rng(19);
    for(int trial=0;trial<4000;++trial){
        string raw;
        for(int k=rng()%100;k;--k)raw+=char(rng()&255);
        auto mixed=" "+raw+" use orbit kit and C++ with core audio";
        assert(Dictionary::digits(d.format(mixed))==Dictionary::digits(mixed));
        assert(d.format(mixed,"",true,false)==mixed);
    }
    puts("Dictionary rules, literal edits, homonyms, C++ evidence, rejection and 4000 byte sequences passed");
}
static void speechLiterals(){
    unsigned cases=0;
    for(auto [open,close]:std::array<std::pair<string,string>,5>{{{"\"","\""},{"'","'"},{"“","”"},{"‘","’"},{"`","`"}}}){
        for(auto x:{"write um as it sounds","use the the article","copy   this  row","please please try again","don’t remove uh the the code","don't remove uh the the code","um   42","write   git hub here","🧭 I I opened the door","do not delete um ever","do it, um, now","copy the   field\tand  stop"}){
            for(bool corrupt:{false,true}){
                auto literal=open+x+close;
                auto raw="Please please check "+literal+" in the app and open git hub for this project.";
                auto alt="Please check "+(corrupt?open+"try GitHub now"+close:literal)+" in the app and open GitHub for this project.";
                auto want="Please check "+literal+" in the app and open GitHub for this project.";
                Session s;
                assert(s.start());s.useDictionary=true;
                int slot=s.voice(0);
                assert(s.hear(1,slot,raw,"",false));
                assert(s.assist(1,slot,1,alt,true));
                ++cases;
                auto draft=s.output(false);
                assert(s.hear(1,slot,raw,"",true));
                auto ready=s.output();
                assert(ready==want&&draft==want);
                assert(s.output()==ready);
            }
        }
    }
    assert(cases==120);
    for(auto [raw,want]:std::array<std::pair<string,string>,8>{{{"Please, please stop.","Please stop."},{"Why, um, should we go?","Why should we go?"},{"The the area.","The area."},{"Can you please please?","Can you please?"},{"Go ahead, um.","Go ahead."},{"I uh I think so.","I think so."},{"Is it very very slow?","Is it very very slow?"},{"Do not, um, change my mind.","Do not change my mind."}}}){
        assert(spoken(raw)==want);
    }
    for(string phrase:{"Keep 'a don't  uh run' exactly.", "Say “I I agree”.", "Read:('the the').",
            "Print \"she said \\\"uh\\\" and uh again\".", "Write the `the the\tx` token.",
            "Keep ‘don't it’s um now’ or ‘we we’ in place.", "Use\t\"the the   um\" here.",
            "Show ‘the the’ and \"um uh\" again.", "Show \"um   I I  post", "Set \"I I\" and `a  a` to \"um\".",
            "The U.M. example.", "I. I thought you said no.", "Never remove no no or no, no."}){
        auto expected=phrase;
        if(expected.starts_with("Use\t"))expected[3]=' ';
        assert(spoken(phrase)==expected);
    }
    for(string w:{"the the","uh  uh","I I","um uh","please please","we we","a a"}){
        for(string head:{"","Can you keep ","👋 ","It’s the phrase "}){
            string q=head+"“say "+w+" as is”";
            assert(spoken(q)==q);
            for(size_t i=0;i<=q.size();i++){
                auto prefix=q.substr(0,i);
                while(!prefix.empty()&&space(prefix.back())&&prefix.find("“")==string::npos)prefix.pop_back();
                assert(spoken(prefix)==prefix);
            }
        }
        Session s;assert(s.start());
        s.edit(w,0);assert(s.output()==w);
    }
    puts("120 spoken quote pairs, progressive drafts, contractions, escapes, punctuation and typed controls passed");
}
static void signTests(){
    Decoder local={
        [](Token t,unsigned slot,double hz){return speech_begin(t,int(slot),hz,false);},
        speech_push,speech_end,speech_drop
    };
    Engine e;
    std::vector<float> x(1920,.02f);std::fill_n(x.begin(),640,0.f);
    string raw="Use C for the build", plus="Use C++ for the build";
    for(auto v:{"Use C# for this build","Use the letter C for this build","We use C sharp for this build","C plus another thing",
        "Spell C exactly for this build","Compile src/C.mm for this build","Use \"C for the build\"","C++ for this build","We use USB-C for that","C"}){
        assert(!possibleSigns(v,"Use C+ for this build"));
    }
    assert(!possibleSigns(raw,"")&&!possibleSigns(raw,plus)&&!possibleSigns(raw,"Use C + plus for the build"));
    assert(possibleSigns("Use C ?? for the build","")&&possibleSigns(raw,"Use C+ for the build"));
    for(int k=0;k<17;k++){
        e.preferred=k==6?nullptr:&local;
        assert(e.start(16000));auto t=e.session.gate.token;
        e.feed(x);
        assert(e.receive(t,0,"","Use C+ for the build",0));
        if(k==8)e.typed("Term");
        if(k==9)assert(e.session.replace(t,4,6,"Swift"));
        if(k==10)e.session.useDictionary=false;
        if(k==11)assert(e.receive(t,0,plus,"",1));
        assert(!e.signs(t,0,raw,33000));
        e.seal();
        assert(!e.signs(t-1,0,raw,1)&&!e.signs(t,1,raw,1)&&!e.signs(t,0,raw,96000));
        void *handle=nullptr;
        if(k>=6&&k<=11){
            if(k==7)e.session.incomplete=true;
            assert(!e.signs(t,0,raw,33000));
            assert(e.receive(t,0,raw,"",5));
            assert(e.session.issue()&&!streams);
            if(k==9)assert(e.session.output().find("Swift")!=string::npos);
            if(k==11)assert(e.session.output()==plus+".");
            e.session.useDictionary=true;
            continue;
        }
        string candidate=k==12?"Use C ?? for the build":raw;
        auto before=e.session.output(false);
        assert(e.signs(t,0,candidate,33000)==63000);
        assert(e.waiting(t,0)&&!e.waiting(t-1,0)&&!e.signs(t,0,"C++",0));
        assert(!e.receive(t,0,"","Other",0)&&!e.receive(t,0,"","Other",9)&&!e.receive(t,0,"Other","",5));
        assert(e.session.output(false)==before&&!e.session.issue()&&e.session.gate.phase==Drain);
        if(k==5){
            e.abort();
            assert(!e.waiting(t,0)&&!e.receive(t,0,"","",8)&&!e.receive(t,0,plus,"",1)&&!streams);
            continue;
        }
        int status=k==2?8:k==3?2:k==4?3:1;
        auto witness=k==13?"Use C+ for the build":k==14?"Other C++ in the example":k==15?"Use C# for the build":plus;
        assert(e.receive(t,0,witness,"",status,&handle,k==1?96000:k==16?100001:95999));
        assert(!e.waiting(t,0)&&e.session.issue()&&!e.session.issue()&&e.nativeFinals==1&&!e.fault);
        auto chosen=e.session.output();
        assert(chosen==(k==0||k==12?plus:raw)+".");
        assert(!e.receive(t,0,plus,"",1)&&!e.receive(t,0,"","",8)&&e.session.output()==chosen);
        assert(bool(handle)==(k==2));
        if(handle){speech_end(handle,true);speech_drop(handle);}
        assert(streams==0);
    }
    puts("Spoken symbols, literal C, time limit, cancellation, ignored late evidence and comparison passed");
}
static void nativeRace(){
    Decoder local={
        [](Token t,unsigned slot,double rate){return speech_begin(t,int(slot),rate,false);},
        speech_push,speech_end,speech_drop
    };
    Decoder unavailable={[](Token,unsigned,double)->void*{return nullptr;},nullptr,nullptr,nullptr};
    Engine e;
    std::vector<float> pcm(2000,.025f);std::fill_n(pcm.begin(),640,0.f);
    for(int i=0;i<6;++i){
        e.preferred=i==4?&unavailable:&local;
        assert(e.start(16000));auto t=e.session.gate.token;
        e.feed(pcm);
        void *handle=nullptr;
        if(i==2)e.receive(t,0,"Apple","",1);
        if(i==3)e.typed("kept");
        e.seal();
        assert(!e.receive(t-1,0,"stale","",5,&handle)&&!handle);
        assert(e.receive(t,0,"Chosen.","",5,i==1?nullptr:&handle));
        assert(e.session.issue());
        assert(bool(handle)==(i==0||i==5));
        auto txt=e.session.output();
        assert(!e.receive(t,0,"Replace this","",1)&&e.session.output()==txt);
        if(handle){
            assert(streams==1);
            speech_end(handle,i==5);
            speech_drop(handle);
        }
        assert(!streams);
    }
    for(int scenario=0;scenario<7;++scenario){
        e.preferred=scenario==0?&unavailable:&local;
        assert(e.start(16000));auto t=e.session.gate.token;
        e.feed(pcm);
        assert(e.nativeOpens==(scenario?1:0));
        assert(!e.receive(t,0,"","new",9)==!scenario);
        assert(!e.receive(t-1,0,"","stale",9));
        if(scenario){
            assert(!e.receive(t,0,"","temporary",0));
            assert(e.session.output(false)=="New");
        }
        e.seal();
        if(!scenario){
            e.receive(t,0,"Original.","",5);
            assert(e.session.output()=="Original.");
        }else if(scenario==1){
            e.receive(t,0,"","",6);
            e.receive(t,0,"Apple.","",1);
            assert(e.session.output()=="Apple."&&!e.nativeFinals);
        }else if(scenario==2){
            e.receive(t,0,"Fallback.","",1);
            assert(e.session.output(false)=="New");
            e.receive(t,0,"Chosen.","",5);
            assert(e.session.output()=="Chosen."&&e.nativeFinals==1);
        }else if(scenario==3){
            e.receive(t,0,"Apple.","",1);e.receive(t,0,"","",8);
            assert(e.session.output()=="Apple."&&!e.nativeFinals);
        }else if(scenario==4){
            e.receive(t,0,"","",5);
            assert(!e.receive(t,0,"","late",9));
            e.receive(t,0,"Apple.","",1);
            assert(e.session.output()=="Apple."&&!e.nativeFinals);
        }else if(scenario==5){
            e.receive(t,0,"","",3);e.receive(t,0,"Local.","",5);
            assert(!e.fault&&e.session.output()=="Local."&&e.nativeFinals==1);
        }else{
            e.abort();assert(!e.session.issue()&&!streams);continue;
        }
        assert(!streams&&e.session.issue()&&!e.session.issue());
        assert(!e.receive(t,0,"Unwanted","",5)&&!e.receive(t,0,"","late",9));
    }
    unsigned step=0,decoded=0;
    for(unsigned n=17920;n<9600000;n+=8960){
        auto w=clips(step,n-step,n);
        assert(w.valid&&!(w.offset%1280)&&w.length<=107520);
        auto v=decodeWindow(w.first,decoded,w.length/1280,false,false);
        auto draft=decodeWindow(w.first,decoded,w.length/1280,false,true);
        assert(draft.valid&&v.valid&&draft.next==decoded&&v.next==decoded+7);
        step+=w.offset;decoded=v.next;
        auto end=decodeWindow(w.first,decoded,w.length/1280,true,false);
        assert(end.valid&&end.next==n/1280);
    }
    puts("Local model selection, missing weights, errors, cancellation, deadline fallback and ten-minute window order passed");
}
static void race(){
    Engine e;
    std::vector<float> silence(48000,0),word(12000,.025f);std::fill_n(word.begin(),1920,0.f);
    assert(e.start(48000));
    auto token=e.session.gate.token;
    e.feed(silence);
    assert(streams==0);
    e.feed(word);
    assert(streams==2);
    e.typed("tmp");e.typed("File-A_2.h");
    e.feed(silence);
    assert(streams==2&&e.tape.typing);
    assert(e.feed(word));
    e.seal();
    assert(streams==4&&!e.session.issue());
    assert(e.receive(token,2,"And shake.","",1));
    assert(e.receive(token,2,"And check.","",5));
    assert(!e.receive(token,2,"late","",1));
    assert(!e.session.issue());
    assert(e.receive(token,0,"Open.","",1));
    assert(e.receive(token,0,"","",8));
    assert(!e.receive(token,0,"later","",5));
    assert(streams==0&&e.session.issue()&&e.session.output()=="Open File-A_2.h and check.");
    assert(e.start(48000));
    token=e.session.gate.token;
    e.feed(word);e.abort();
    assert(!e.receive(token,0,"forbidden","",5)&&streams==0);
    assert(e.start(48000));
    e.feed(word);e.seal();
    assert(!e.receive(token,0,"prior","",5));
    token=e.session.gate.token;
    e.receive(token,0,"","",6);e.receive(token,0,"","",2);
    assert(e.fault&&e.session.incomplete&&streams==0);
    e.abort();
}
static void revisions(){
    Session s;
    s.start();auto token=s.gate.token;int a=s.voice(0);
    s.hear(token,a,"","Bring the green folder",false);
    assert(s.replace(token,10,15,"blue"));
    assert(s.output(false)=="Bring the blue folder");
    s.hear(token,a,"","Bring the green folder to my desk",false);
    assert(s.output(false)=="Bring the blue folder to my desk");
    assert(s.replace(token,0,5,"Move"));
    s.closeVoice();s.hear(token,a,"Bring the grey folder to my desk.","",true);
    assert(s.output()=="Move the blue folder to my desk.");
    s.edit("a.b",30);
    assert(s.output(false)=="Move the blue folder to my desk a.b");
    assert(!s.replace(token+1,0,2,"oops"));
    assert(!s.replace(token,0,500,"oops"));
    assert(s.replace(token,0,s.output(false).size(),"🧭/北"));
    assert(!s.replace(token,1,2,"bad"));
    assert(s.replace(token,0,4,"File"));
    assert(s.output()=="File/北");
    s.apply(Seal,token);assert(!s.replace(token,0,0,"bad"));
    assert(s.issue()&&s.start()&&s.edits.empty());
    a=s.voice(0);s.hear(s.gate.token,a,"","The green",false);
    s.replace(s.gate.token,4,9,"blue");
    s.hear(s.gate.token,a,"The grey door opens.","",true);
    assert(s.output()=="The blue door opens.");
    OptionTap tap{};
    for(unsigned k:{58,61}){
        assert(!releaseOption(tap,k,true,false));
        assert(releaseOption(tap,k,false,false));
        assert(!releaseOption(tap,k,false,false));
        assert(!releaseOption(tap,k,true,false));
        assert(!releaseOption(tap,0,false,true));
        assert(!releaseOption(tap,k,false,false));
    }
    puts("User corrections, recognition revisions, unicode ranges and Option gestures passed");
}
static void corrections(){
    string a="Please open the reeforge project and take a look at the file";
    string b="Please open the Reforge project and take";
    auto u=blend(a,b,false);
    assert(u=="Please open the Reforge project and take a look at the file");
    assert(blend(a,b+" every remaining item in a new document",false)==u);
    assert(blend(a,"No please open the Reforge project and take",true)==a);
    assert(blend(a,"Do not open the Reforge project and take",true)==a);
    assert(blend(a,"What the weather will look like tomorrow at the file",true)==a);
    assert(blend(a,"The longer choice is probably out of the question please open the Reforge project and take",false)==a);
    assert(blend(a,"",true)==a&&blend("",b,true).empty());
    assert(blend("A sentence.","A sentence!",true)=="A sentence!");
    assert(blend("A sentence.","A sentence!",false)=="A sentence.");
    assert(blend("The project uses app kit and swift UI in this build","The project uses AppKit and SwiftUI in this build.",false)=="The project uses AppKit and SwiftUI in this build");
    assert(blend("It is my go again","It is MyGo again",true)=="It is my go again");
    assert(blend("The hive outside is yellow","The Hive outside is yellow",true)=="The hive outside is yellow");
    assert(blend("Please open the project","Please OpenAI the project",true)=="Please open the project");
    assert(blend("Use the open API with this project","Use the OpenAI API with that project",true)=="Use the open API with this project");
    assert(blend("Use the open A I API with this project","Use the OpenAI API with that project",true)=="Use the OpenAI API with this project");
    assert(blend("Please use C plus plus for this test","Please use C++ for this test.",true)=="Please use C++ for this test.");
    assert(blend("Please use C++ for this test","Please use C++ for this test.",true)=="Please use C++ for this test.");
    assert(blend("Bring the green folder to my desk","Bring the blue folder to my desk",true)=="Bring the green folder to my desk");
    assert(blend("Build the local code for 100 people by Friday","Build the local code for GitHub people by Friday",false)=="Build the local code for 100 people by Friday");
    assert(blend("This is an app that can never be updated over the network","This is an app that can Reforge be updated over the network",true)=="This is an app that can never be updated over the network");
    for(auto [prior,next]:std::vector<std::pair<string,string>>{
        {"an open API","an OpenAI API"},{"an open eye on","an OpenAI on"},{"c-plus-plus","C++"},
        {"variable named \"github\"","variable named \"GitHub\""},{"openai package","OpenAI package"},{"appkit shim","AppKit shim"},
        {"git-hub","GitHub"},{"the metal frame","the Metal frame"},{"OpenGL","OpenAI"},{"OpenAL","OpenAI"},{"OpenCL","OpenAI"},{"OpenAPI","OpenAI"},{"UIKit","AppKit"},
        {"WebKit","AppKit"},{"GitLab","GitHub"},{"C","C++"},{"C#","C++"},{"--swift","--SwiftUI"},
        {"src/openai.hpp","src/OpenAI.hpp"},{"openai.txt","OpenAI.txt"},{"git-lab","GitHub"},{"openai_32","OpenAI_32"},
        {"GitLab instead of GitHub","GitHub instead of GitLab"},{"no open ai","OpenAI"},{"never app kit","AppKit"},
        {"JavaScript","TypeScript"},{"USB-C","C++"},{"Swift","SwiftUI"},{"OpenAL","open ai"}}){
        auto local="Use "+prior+" for the release build on the desktop today";
        for(bool final:{false,true})assert(blend(local,"Use "+next+" for the release build on the desktop today",final)==local);
    }
    for(auto num:{"4","42","-4.2","4.2%","4:2","4/2","4-2","4 2","4,2"}){
        string local="Set it to 4.2 and press the blue button now.";
        string cloud="Set it to "+string(num)+" and press the blue button now.";
        assert(blend(local,cloud,true)==local);
    }
    Session s;
    assert(s.start());Token t=s.gate.token;
    int i=s.voice(0);
    assert(s.assist(t,i,1,b,false));
    assert(s.output(false).empty());
    assert(s.hear(t,i,"",a,false));
    assert(s.output(false)==u);
    assert(!s.assist(t,i,0,"late",false)&&!s.assist(t,i,1,"duplicate",true));
    assert(!s.assist(t+1,i,2,b,true)&&!s.assist(t,i+1,2,b,true));
    s.closeVoice();
    s.edit("雪/Hello.cpp",45);
    assert(!s.assist(t,i+1,1,"overwrite",true));
    int j=s.voice(60);
    assert(s.hear(t,j,"","And send the final copy",false));
    assert(s.assist(t,i,2,b,true));
    assert(!s.assist(t,i,3,"overwritten",false));
    auto draft=s.output(false);
    assert(draft==u+" 雪/Hello.cpp and send the final copy");
    auto p=draft.find("final");
    assert(s.replace(t,p,p+5,"correct"));
    assert(!s.assist(t,j,1,"And send the original copy",false));
    s.closeVoice();
    assert(s.apply(Seal,t));
    assert(s.hear(t,i,a,"",true));
    assert(s.hear(t,j,"And send the final copy.","",true));
    assert(!s.assist(t,j,1,"late change",true));
    assert(s.output()==u+" 雪/Hello.cpp and send the correct copy.");
    assert(s.issue()&&!s.issue());
    assert(!s.assist(t,j,2,"post",false));
    assert(s.start());
    i=s.voice(0);
    assert(!s.assist(t,i,3,"old take",false));
    assert(s.apply(Cancel,t+1)&&!s.assist(t+1,i,1,"cancel",true));
    std::mt19937 random(18);
    for(int round=0;round<2500;round++){
        Session batch;
        assert(batch.start());
        auto tid=batch.gate.token;
        int count=1+random()%8;
        std::string result;
        for(int q=0;q<count;q++){
            auto v=batch.voice(q);
            auto code=string("file/Γ_")+std::to_string(q)+".hpp";
            assert(batch.hear(tid,v,a,"",false));
            batch.closeVoice();batch.edit(code,q+1);
            if(q)result+=" ";
            result+=(q?"p"+u.substr(1):u)+" "+code;
        }
        assert(batch.apply(Seal,tid));
        for(int q=count-1;q>=0;q--){
            assert(!batch.assist(tid,2*q+1,1,b,true));
            if(random()%2&&q>0)assert(batch.hear(tid,2*q,a,"",true));
            assert(batch.assist(tid,2*q,2,b,true));
            assert(!batch.assist(tid,2*q,3,a,true));
            if(!batch.runs[2*q].final)assert(batch.hear(tid,2*q,a,"",true));
        }
        assert(batch.issue()&&batch.output()==result);
    }
    puts("2,500 out-of-order live corrections, literal spans, manual edits, stale results, digits and negations passed");
}
static void ingress(){
    std::mt19937 rng(29);
    Ingress<1024> q;
    std::array<float,1025> data;
    unsigned pos=0;
    for(auto first:{0ULL,1ULL,0x100000040ULL,~0ULL}){
        Ingress<16> a;
        float vals[16]{};
        assert(!a.push(vals,0,42));
        assert(a.push(vals,1,first));
        unsigned n=0;
        auto seen=[&](auto part){
            assert(a.firstHost.load(std::memory_order_relaxed)==first);
            n+=part.size();
        };
        assert(a.drain(seen)&&n==1);
        assert(a.push(vals,16,42)&&a.drain(seen)&&n==17);
        assert(a.push(vals,4,101)&&a.push(vals,4,202));
        a.seal();
        assert(!a.push(vals,4,303)&&a.drain(seen)&&n==25);
    }
    for(unsigned k=0;k<4000;k++){
        unsigned n=rng()%1024+1;
        for(unsigned j=0;j<n;j++)data[j]=float(pos+j);
        assert(q.push(data.data(),n));
        assert(q.drain([&](auto part){for(auto v:part)assert(v==float(pos++));}));
    }
    assert(q.push(data.data(),1024));
    assert(!q.push(data.data(),1)&&!q.drain([](auto){abort();}));
    q.seal();
    assert(q.ended()&&!q.push(data.data(),1));
    Ingress<16> bad;
    assert(!bad.push(nullptr,8,91)&&bad.ended()&&!bad.firstHost.load());
    assert(!fits(0,0,0,8)&&!fits(1,0,1,8)&&!fits(0,5,4,8));
    assert(!fits(spill-3,spill-2,2,8)&&fits(spill-3,spill-2,1,8));
    Ingress<8192> stream;
    constexpr unsigned total=4000000;
    std::thread producer([&]{
        std::mt19937 gen(341);
        std::array<float,900> block;
        for(unsigned k=0;k<total;){
            auto n=std::min<unsigned>(gen()%900+1,total-k);
            while(k+n>stream.tail.load(std::memory_order_acquire)+8192)std::this_thread::yield();
            for(unsigned j=0;j<n;++j)block[j]=float(k+j);
            assert(stream.push(block.data(),n,0x100002003ULL+k));k+=n;
        }
        stream.seal();
        assert(!stream.push(block.data(),1));
    });
    pos=0;
    while(pos<total){
        assert(stream.drain([&](auto part){assert(stream.firstHost.load(std::memory_order_relaxed)==0x100002003ULL);for(auto v:part)assert(v==float(pos++));}));
        std::this_thread::yield();
    }
    producer.join();
    assert(pos==total&&stream.ended());
    for(unsigned k=0;k<150;k++){
        Ingress<1024> end;
        assert(end.push(data.data(),3));
        std::thread late([&]{end.push(data.data(),100);});
        end.seal();
        auto count=end.head.load()&indexMask;
        late.join();
        assert(count==(end.head.load()&indexMask)&&(count==3||count==103));
        unsigned got=0;
        assert(end.drain([&](auto x){got+=x.size();}));
        assert(got==count&&!end.push(data.data(),2));
        assert(end.drain([](auto){abort();}));
    }
    puts("Capture order, rollover, overload, 4 million concurrent frames and 150 shutdown races passed");
}
static void optionTests(){
    for(unsigned ms:{0u,1u,64u,65u,150u,299u,300u,301u,499u,10000u,~0u})
    for(bool valid:{false,true})for(bool up:{false,true})
    for(auto phase:{Idle,Live,Drain,Polish,Issued,Aborted})
    for(bool demo:{false,true})for(bool stale:{false,true})
    for(auto trigger:{Trigger::Empty,Trigger::Start,Trigger::End,Trigger::Pressed,Trigger::Preview}){
        Gate g={5,phase,0};
        Press p={trigger,stale?4ull:5ull};
        auto action=optionStep(p,g,valid,up,ms,demo),want=Effect::None;
        if(!stale){
            if(demo){
                if(valid&&up&&trigger==Trigger::Preview)want=Effect::ClosePreview;
            }else if(phase==Live){
                if(trigger==Trigger::Pressed){
                    if(!valid)want=Effect::Cancel;
                    else if(up)want=ms<300?Effect::Latch:Effect::Send;
                }
                if(valid&&up&&trigger==Trigger::End)want=Effect::Send;
            }else if(valid&&trigger==Trigger::Start&&(phase==Idle||phase==Aborted||phase==Issued)){
                if(ms<300)want=up?Effect::Tap:Effect::None;
                else want=up?Effect::Late:Effect::Begin;
            }
        }
        assert(action==want);
    }
    puts("Option tap, hold, interruptions and prior releases passed 5280 combinations");
}
#include "switch_test.hpp"
static void keyNoise(){
    unsigned cases=0;
    for(unsigned rate:{8000,16000,22050,44100,48000,96000})for(unsigned i=0;i<32;++i){
        Engine e;
        e.relay=[](Token,unsigned,double,const float*,int){assert(false);};
        auto noise=[&](unsigned k,unsigned ms){
            auto x=switches(rate,k,ms);
            for(size_t j=0;j<x.size();j+=367)
                assert(!e.feed(std::span(x).subspan(j,std::min<size_t>(367,x.size()-j))));
            assert(!streams&&e.streams.empty()&&!e.tape.firstGate&&e.session.active==-1);
        };
        assert(e.start(rate));auto &s=e.session;
        noise(i,i==31?4100:54+i*19);
        e.seal();
        assert(s.output().empty()&&s.issue()&&!e.receive(s.gate.token,0,"Yeah.","",5));
        assert(e.start(rate));
        int j=s.voice(0);
        assert(j==0&&s.hear(s.gate.token,j,"","Find a better place",false));
        string literal;
        for(char c:string("? etc")){
            literal+=c;e.typed(literal);
            noise(i+unsigned(c),81+i*8);
            assert(s.runs.size()==2&&e.tape.typing&&s.output(false)=="Find a better place"+literal);
        }
        e.seal();
        assert(s.hear(s.gate.token,j,"Find a better place?","",true));
        assert(s.output()=="Find a better place? etc"&&s.issue()&&!s.issue());
        ++cases;
    }
    Session s;assert(s.start());s.edit("e",0);
    for(char c:string("tc")){
        auto v=s.voice(1);assert(v>=0&&s.closeVoice()==v);
        assert(s.hear(s.gate.token,v,"","",true));
        s.edit(string(1,c),2);
    }
    assert(s.output()=="etc"&&s.output(false)=="etc");
    printf("%u switch-noise cases on opening and between typed letters, no decoder or relay, empty segment and late punctuation passed\n",cases);
}
static void quietReturn(){
    for(unsigned x=0;x<4096;++x){
        bool adjacent=false;
        for(unsigned j=0;j<8;j++)adjacent|=((x>>j)&31)==31;
        assert(canResume(x,x,true)==(std::popcount(x)>=6&&adjacent));
        assert(!canResume(x,x,false)&&!canResume(x,0,true));
    }
    for(unsigned hz:{8000,16000,22050,24000,44100,48000,96000,192000}){
        Tape t;t.reset(hz);
        const unsigned w=t.width;
        std::vector<float> old(w*80+w/3,.14f),soft(w*8,.00024f),quiet(w*6,.000037f);
        t.feed(old,[](auto,bool){});
        t.key();
        auto none=[](auto,bool){assert(false);};
        t.feed(quiet,none);
        t.feed(std::span(soft).first(w*4),none);
        t.key();
        t.feed(quiet,none);
        std::vector<float> out;
        int starts=0;
        t.feed(soft,[&](auto x,bool begin){out.insert(out.end(),x.begin(),x.end());starts+=begin;});
        assert(starts==1&&!t.waiting&&!t.typing);
        auto expected=quiet;expected.insert(expected.end(),soft.begin(),soft.end());
        assert(out==expected);
        t.key();
        std::vector<float> click(w*90,.00005f);
        for(unsigned i=0;i<click.size();i+=9*w)click[i]=.7f;
        t.feed(click,none);
        assert(t.roll.size()<=w*47);
    }
    puts("Post-edit quiet speech, partial bins, two edits, first word and keyboard impulses passed");
}
static void background(){
    auto sound=[](Tape& a,unsigned bins,float level,std::initializer_list<unsigned> bumps,float scale){
        std::vector<float> v(a.width*bins,level);
        for(auto i:bumps){
            assert(i<bins);
            std::fill_n(v.data()+i*a.width,a.width,level*scale);
        }
        for(size_t j=0;j<v.size();){
            size_t n=std::min<size_t>(v.size()-j,67+j%839);
            a.feed(std::span<const float>(v).subspan(j,n),[](auto,bool){});
            j+=n;
        }
        assert(a.bins==bins);
        return a.stationary();
    };
    for(int rate:{16000,22050,44100,48000})for(float low:{1.f/32768,1.f/16}){
        Tape x;
        auto steady=[&](unsigned n,std::initializer_list<unsigned> bumps={},float scale=1.f){
            x.reset(rate);return sound(x,n,low,bumps,scale);
        };
        assert(!steady(11)&&steady(12)&&steady(384)&&!steady(385));
        assert(steady(64,{2,63},8)&&!steady(64,{2,44,63},2.01f));
        assert(steady(64,{0,18,62},2)&&steady(64,{1,3,5,7,9,11},1.5f));
        assert(steady(64,{60,61,62,63},1.25f)&&!steady(64,{60,61,62,63},1.26f));
        assert(steady(64,{0,1,2,4,5,6},1.8f)&&!steady(64,{0,1,2,3},1.8f));
        x.reset(rate);
        assert(sound(x,24,0,{},1));
    }
    Engine e;
    auto&s=e.session;
    for(int i=0;i<12;++i){
        assert(e.start(48000));
        auto t=s.gate.token;
        assert(!e.finishIntent(false,true).accepted&&s.gate.phase==Live);
        if(i==1)assert(!sound(e.tape,50,.00001f,{19,20,21,22},1.32f));
        else assert(sound(e.tape,50,.00001f,{29},12));
        if(i==2)e.typed("Okay.");
        else{
            assert(s.voice(0)==0);
            assert(s.hear(t,0,"","Okay.",false));
            if(i==3)assert(s.replace(t,0,5,"Okay."));
            if(i==4)assert(s.replace(t,0,5,"Yeah."));
            if(i==5||i==6){
                assert(s.closeVoice()==0);
                if(i==5)s.edit("Start.",100);
                else{
                    assert(s.voice(100)==1);
                    assert(s.hear(t,1,"Stop.","",true));
                }
            }
            if(i==7){
                e.abort();assert(s.gate.phase==Aborted&&!e.finishIntent(false,true).accepted);
                continue;
            }
        }
        e.seal();
        if(i!=2){
            assert(s.gate.phase==Drain&&!e.finishIntent(false,true).accepted);
            assert(!s.hear(t-1,0,"Old.","",true));
            assert(s.hear(t,0,i==8?"":i==11?"Stop.":"Okay.","",true,i==9));
        }
        assert(s.gate.phase==Polish);
        auto text=s.output();
        assert(text.empty()==(i==8));
        if(i==4)assert(text=="Yeah.");
        if(i==0||i==1||i==2||i==3)assert(text=="Okay.");
        bool hold=i==0||i==11;
        auto c=e.finishIntent(i==10,!text.empty());
        assert(c.accepted&&c.send!=hold&&s.gate.phase==(hold?Aborted:Issued));
        assert(!s.hear(t,0,"Late.","",true)&&s.output()==text);
        auto again=e.finishIntent(true,true);
        assert(!again.accepted&&!again.send&&!s.issue());
    }
    puts("Short replies, edits, noise, practice, cancellations and replay passed");
}
static void revisedWords(){
    unsigned checks=0;
    auto check=[&](string before,string selected,string replacement,string later,string expected){
        for(bool final:{false,true}){
            Session s;
            assert(s.start()&&s.voice(0)==0);
            auto t=s.gate.token;
            assert(s.hear(t,0,"",before,false));
            auto pos=before.rfind(selected);
            assert(pos!=before.npos&&s.output(false)==before);
            assert(s.replace(t,pos,pos+selected.size(),replacement));
            assert(s.output(false)==before.substr(0,pos)+replacement+before.substr(pos+selected.size()));
            if(final)assert(s.closeVoice()==0&&s.apply(Seal,t));
            assert(s.hear(t,0,final?later:"",final?"":later,final));
            assert(s.output(final)==expected);
            ++checks;
        }
    };
    for(string head:{"Please use the ","Bring 🧭 the ","Open the ","Can we try the "}){
        for(auto words:std::array<std::array<string,3>,5>{{
            {"blue","black","orange"},{"week","month","year"},{"cat","car","bat"},{"east","west","north"},{"红","绿","黑"}}}){
            auto [old,next,text]=words;
            for(string tail:{".","?",", please."," before lunch."}){
                check(head+old,old,text,head+next+tail,head+text+tail);
                check(head+old,old,text,head+old+tail,head+text+tail);
                check(head+old,old,text,head+"new "+old+tail,head+"new "+text+tail);
                check(head+old,old,text,head+"very last "+old+tail,head+"very last "+text+tail);
            }
            for(string sep:{" not the "," instead of "," next to the "," and "," or ",", not the "," before the "}){
                auto tail=sep+old+".";
                check(head+old,old,text,head+next+tail,head+text+tail);
            }
            check(head+old,old,text+"!",head+next+"?",head+text+"!");
        }
    }
    for(string head:{"We ","Maybe we ","I believe they "}){
        for(auto [word,negative]:std::array<std::pair<string,string>,7>{{
            {"will","won't"},{"can","cannot"},{"can","can’t"},{"do","don't"},{"would","wouldn’t"},{"should","shouldn't"},{"could","couldn’t"}}}){
            for(string mark:{".","!","?"}){
                check(head+word,word,"must"+mark,head+negative+".",head+"must not"+mark);
                check(head+word,word,"must not"+mark,head+negative+"?",head+"must not"+mark);
            }
            for(string ending:{"."," move the files."}){
                check(head+word,word,"must",head+negative+ending,head+"must not"+ending);
                check(head+word,word,"may not",head+negative+ending,head+"may not"+ending);
                check(head+word,word,"won’t",head+negative+ending,head+"won’t"+ending);
            }
        }
    }
    check("No, take the side ent","ent","exit","No, take the side entrance.","No, take the side exit.");
    check("Try the gain","ain","rid","Try the gains again.","Try the grids again.");
    check("I meant the coroner","coroner","table","I meant the corner on the other side.","I meant the table on the other side.");
    check("Actually I","I","we","Actually, I think we can.","Actually, we think we can.");
    check("Open folder","folder","file","Open my source folder first.","Open my source file first.");
    check("Start","Start","Pause","Do not start recording.","Do not Pause recording.");
    check("The first call uses core","uses","needs","The first call uses Core Audio.","The first call needs Core Audio.");
    printf("%u whole and partial word changes across later recognizer revisions passed\n",checks);
}
int main(){
    background();
    revisedWords();
    for(unsigned mask=0;mask<128;++mask){
        bool expect=(mask&31)==31&&(mask&96);
        for(unsigned a:{0u,6u,7u,14u,81u,82u,~0u})for(unsigned b:{0u,10u,11u,18u,19u,85u,86u,~0u})
            assert(useLead(mask&1,mask&2,mask&4,mask&8,mask&16,mask&32,mask&64,a,b)
                ==(expect&&a>=7&&a<=81&&b==a+4));
    }
    for(unsigned size=0;size<36000;size++){
        bool yes=tryLead(0,size,17920,false,false);
        assert(yes==(size>=17920&&size<=33920));
        assert(!tryLead(0,size,17920,true,false)&&!tryLead(0,size,17920,false,true));
        if(yes){
            auto w=clips(0,size+leadSamples,openingSamples+leadSamples);
            assert(w.valid&&!w.offset&&w.length==23040);
            auto a=decodeWindow(0,0,14,false,false),b=decodeWindow(0,0,18,false,false);
            assert(a.valid&&b.valid&&b.next==a.next+4);
        }
    }
    puts("First-window shift, stream bounds, one-word and context gates passed");
    assess();
    productSpaces();
    wordUses();
    lexiconTests();
    quietReturn();keyNoise();
    optionTests();
    ingress();
    corrections();
    signTests();speechLiterals();
    nativeRace();
    revisions();
    race();
    assert(spoken("Um, please, please open the the file.")=="please open the file.");
    assert(spoken("Is this very very important?")=="Is this very very important?");
    assert(spoken("uh, um").empty());
    Session s;
    assert(s.start());
    auto t=s.gate.token;
    int a=s.voice(0);
    assert(s.hear(t,a,"","um open the file",false));
    s.closeVoice(); s.edit("path/to/A.hpp",115);
    int b=s.voice(300);
    s.closeVoice();
    assert(s.apply(Seal,t));
    assert(!s.issue());
    assert(s.hear(t,b,"And check, uh, this.","",true));
    assert(!s.hear(t,b,"duplicate","",true));
    assert(!s.issue());
    assert(s.hear(t,a,"Um, open the file.","",true));
    assert(s.output()=="Open the file path/to/A.hpp and check this.");
    assert(s.issue()&&!s.issue());
    assert(s.start());
    assert(!s.hear(t,0,"old","",true));
    t=s.gate.token;
    assert(s.apply(Cancel,t));
    assert(!s.apply(Seal,t)&&!s.issue());
    assert(s.start());
    s.edit("   A_b/👩🏽‍🚀.h?!  ",0);
    assert(s.output()=="   A_b/👩🏽‍🚀.h?!  ");
    std::mt19937 rng(1122);
    for(int z=0;z<10000;z++){
        Session u;u.start();
        auto token=u.gate.token;
        std::vector<int> order;
        string expected;
        int n=rng()%20+1;
        for(int j=0;j<n;j++){
            order.push_back(u.voice(j*10));u.closeVoice();
            string lit="⟦"+std::to_string(j)+" /Aa_b.Ω!⟧";
            u.edit(lit,j*10+1);
            expected+=(j?" ":"")+string("Test ")+lit;
        }
        std::shuffle(order.begin(),order.end(),rng);
        u.apply(Seal,token);
        for(auto k:order){
            assert(!u.issue());
            assert(!u.hear(token-1,k,"late","",true));
            assert(!u.hear(token,k+1,"overwrite","",true));
            assert(u.hear(token,k,"Test.","",true));
            assert(!u.hear(token,k,"duplicate","",true));
        }
        assert(u.issue()&&u.output()==expected);
    }
    for(int rate:{16000,24000,44100,48000,96000}){
        Tape v; v.reset(rate);
        std::vector<float> pcm(rate*4);
        pcm[rate*2]=.93;
        for(int k=3*rate;k<rate*4;k++)pcm[k]=.01;
        auto feed=[&](auto push){
            for(size_t i=0;i<pcm.size();){
                size_t m=std::min<size_t>(rng()%4900+1,pcm.size()-i);
                v.feed(std::span(pcm).subspan(i,m),push);i+=m;
            }
        };
        feed([](auto,bool){});
        assert(v.bins==400&&v.seconds()==4&&v.ago(199).peak==.93f);
        assert(v.ago(200).peak==0 && std::abs(v.ago(0).rms-.01)<.00001);
        v.reset(rate);v.key();int starts=0;size_t bytes=0;
        feed([&](auto x,bool start){starts+=start;bytes+=x.size();});
        assert(starts==1&&bytes>=size_t(rate)&&bytes<1.25*rate);
    }
    Tape pulse; pulse.reset(48000);
    std::vector<float> impulse(4800);
    std::fill_n(impulse.begin()+960,480,.08f);
    pulse.feed(impulse,[](auto,bool){});
    int bins=0;for(int k=0;k<10;k++)if(pulse.ago(k).rms>.001)bins++;
    assert(bins==1 && pulse.ago(7).peak==.08f);
    printf("10ms burst: %d active 10ms bin, 0 trailing bins\n",bins);
    scope::Motion reactive;
    reactive.update(pulse,1.,true);
    float brightest=0;
    for(int i=0;i<12;i++){
        auto u=reactive.at(1.+i/120.,i/120.,true,false);
        if(i<2)assert(u.energy==0);
        assert(0<=u.energy&&u.energy<=1);
        brightest=std::max(brightest,u.energy);
    }
    assert(brightest>.35f);
    assert(reactive.at(1.12,.12,false,false).energy==0);
    assert(reactive.at(1.35,.35,true,false).energy<.01f);
    Tape ambient;ambient.reset(48000);
    std::vector<float> noise(48000,.00155f);
    ambient.feed(noise,[](auto,bool){});
    reactive.update(ambient,2.,false);
    assert(reactive.at(2.,1.,true,false).energy==0);
    reactive.update(pulse,2.,false);
    auto reduced=reactive.at(2.,1.,true,true);
    assert(reduced.energy>0&&reduced.time==0);
    puts("Waveform glow onset, 10 ms impulse, background threshold, silence, stop and Reduce Motion passed");
    scope::Motion motion;
    Tape chunks;chunks.reset(48000);
    double previous=0;
    int distinct=0;
    for(int n=0;n<52;n++){
        chunks.feed(impulse,[](auto,bool){});
        double time=100+n*.1;
        motion.update(chunks,time,true);
        for(int i=0;i<12;i++){
            auto at=time+i/120.;
            auto f=motion.at(at,at-100,true,false);
            double head=double(chunks.bins/2)-f.offset;
            if(n||i)assert(std::abs(head-previous-50./120.)<1e-5);
            previous=head;
            assert(std::abs(f.time-(at-100))<1e-5);
            assert(f.offset>=0&&f.offset<=5.01&&std::isfinite(f.meter));
            ++distinct;
        }
    }
    for(int n=0;n<32;n++){
        chunks.feed(std::span(impulse).first(2400),[](auto,bool){});
        double time=105.2+n*.05;
        motion.update(chunks,time,true);
        for(int i=0;i<6;i++){
            auto at=time+i/120.;
            auto f=motion.at(at,at-100,true,false);
            double head=double((chunks.bins+1)/2)-f.offset;
            assert(std::abs(head-previous-50./120.)<1e-5);
            previous=head;
            ++distinct;
        }
    }
    assert(motion.at(106.8,6.8,true,true).time==0);
    assert(chunks.ago(Tape::capacity).peak==0);
    printf("%d distinct 120 Hz timeline positions across 50 and 100 ms audio blocks\n",distinct);
    puts("10,000 randomized dictations, exact typed spans, stale and duplicate callbacks, 5 sample rates, isolated clicks and quiet speech passed");
}
