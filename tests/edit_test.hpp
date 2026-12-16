#pragma once
static int revisionCheck(){
    auto &s=engine.session;
    int tests=0;
    struct Family{string a,b,c,d;};
    for(auto p:std::array<std::pair<string,string>,3>{{{"Use "," for the demo"},{"Set 🧭 to "," in this panel"},{"Use ",""}}})
        for(auto family:std::array<Family,6>{{{"Web","App","Kit","View"},{"c","b","at","ar"},{"blue","gold"," bird"," bell"},
            {"🟦","🟥","east","west"},{"東","西","側","口"},{"e\u0301","o\u0308","cho","dit"}}})
            for(bool suffix:{true,false})for(bool vary:{true,false})for(bool full:{true,false})@autoreleasepool{
                auto [a,b,c,d]=family;
                if(!suffix&&c.starts_with(' ')){c=strip(c)+" ";d=strip(d)+" ";}
                auto old=suffix?a+c:c+a;
                auto now=suffix?b+c:c+b;
                auto revision=suffix?a+d:d+a;
                auto changed=suffix?b+d:d+b;
                auto [left,right]=p;
                auto initial=left+old+right,edited=left+now+right;
                auto next=vary?left+revision+right:initial;
                auto want=(!full&&vary)?left+changed+right:edited;
                auto literal=full?now:b;
                auto start=left+(full||suffix?"":c);
                auto count=full?old:a;
                if(!engine.start(16000)||s.voice(0)!=0)return 121;
                mode=Rec;manual=false;
                auto t=s.gate.token;
                if(!s.hear(t,0,"",initial,false))return 122;
                syncEditor();
                NSRange range=NSMakeRange(ns(start).length,ns(count).length);
                [writer setSelectedRange:range];
                if(![writer shouldChangeTextInRange:range replacementString:ns(literal)])return 123;
                [writer.textStorage replaceCharactersInRange:range withString:ns(literal)];
                [writer didChangeText];
                if(s.edits.size()!=1||s.edits[0].lo!=start.size()||s.edits[0].hi!=start.size()+count.size()||s.edits[0].literal!=literal||
                   s.output(false)!=edited||![writer.string isEqual:ns(edited)]){
                    printf("authored selection %d failed n=%zu before=[%s] want=[%s] got=[%s] editor=[%s] range=%zu-%zu literal=[%s]\n",tests,s.edits.size(),initial.c_str(),edited.c_str(),s.output(false).c_str(),writer.string.UTF8String,s.edits.empty()?0:s.edits[0].lo,s.edits.empty()?0:s.edits[0].hi,s.edits.empty()?"":s.edits[0].literal.c_str());return 124;
                }
                if(!s.hear(t,0,"",next,false))return 125;
                syncEditor();
                if(s.output(false)!=want||![writer.string isEqual:ns(want)]){
                    printf("live projection %d failed\n",tests);return 126;
                }
                if(s.closeVoice()!=0||!s.apply(Seal,t)||!s.hear(t,0,next,"",true)||s.output()!=want+"."||!s.issue()||s.issue()){
                    printf("final projection %d failed\n",tests);return 127;
                }
                ++tests;hide();
            }
    for(int variation=0;variation<4;++variation)@autoreleasepool{
        if(!engine.start(16000)||s.voice(0)!=0)return 128;
        auto t=s.gate.token;
        mode=Rec;
        if(!s.hear(t,0,"","Use WebKit for testing",false))return 129;
        syncEditor();writer.selectedRange=NSMakeRange(4,6);
        if(variation==0)[writer insertText:@"AppKit" replacementRange:NSMakeRange(NSNotFound,0)];
        else if(variation==1){
            [writer setMarkedText:@"あ" selectedRange:NSMakeRange(1,0) replacementRange:NSMakeRange(NSNotFound,0)];
            if(!s.edits.empty())return 130;
            [writer setMarkedText:@"AppKit" selectedRange:NSMakeRange(6,0) replacementRange:NSMakeRange(NSNotFound,0)];
            [writer unmarkText];
        }else if(variation==2){
            [writer setMarkedText:@"あ" selectedRange:NSMakeRange(1,0) replacementRange:NSMakeRange(NSNotFound,0)];
            [writer setMarkedText:@"WebKit" selectedRange:NSMakeRange(6,0) replacementRange:NSMakeRange(NSNotFound,0)];
            [writer unmarkText];
        }else{
            if(![writer shouldChangeTextInRange:NSMakeRange(4,6) replacementString:@"AppKit"])return 131;
            [writer.textStorage replaceCharactersInRange:NSMakeRange(4,3) withString:@"New"];
            [writer didChangeText];
        }
        if(!s.hear(t,0,"","Use WebView for testing",false))return 132;
        string expected=variation<2?"AppKit":variation==2?"WebView":"NewView";
        if(s.output(false)!="Use "+expected+" for testing"){
            printf("composition %d failed count=%zu value=%s\n",variation,s.edits.size(),s.output(false).c_str());return 133;
        }
        engine.abort();hide();
    }
    printf("%d authored revisions plus insertion, marked commit, marked cancel and mismatched notification passed\n",tests);
    return tests==144?0:134;
}
