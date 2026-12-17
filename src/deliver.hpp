#pragma once
static bool priorAmbiguous,paragraph,webQuotes,lateQuotes,attachment;
static bool deliveryInterrupted(){return stopActivity!=inputActivity();}
static int exactInsert(id field,CFRange range,NSString *text){
    auto value=rangeText(field,range);
    return value?[value isEqualToString:text]:-1;
}
static int observe(CFIndex n,NSString *candidate,NSString **next,int &mismatch){
    auto value=rangeText(rememberedField,{beforeInsert.range.location,n});
    if(!value||CFIndex(value.length)!=n)return -1;
    auto expected=candidate?:[(rendered?:payload) substringToIndex:n];
    if([value isEqualToString:expected])return 1;
    if(candidate&&!lateQuotes)return -2;
    unsigned mask=0;
    bool eligible=!priorAmbiguous;
    for(NSUInteger i=0;i<value.length;i++){
        auto a=[expected characterAtIndex:i],b=[value characterAtIndex:i];
        if(a==b)continue;
        bool contextual=yap::contextualSmartQuote(lateQuotes,a,b);
        mask=contextual?mask|1u:yap::combineMismatch(mask,a,b);
        if(mask==4)return candidate?-2:0;
        eligible&=contextual||yap::newSmartQuote(webQuotes,i,cursor.previous,a,b);
    }
    mismatch=int(mask);
    if(eligible&&mask==1)*next=[value copy];
    else if(candidate)return -2;
    return 0;
}
static bool countMatches(Caret before,Caret after,CFIndex length){
    if(paragraph){
        if(after.count==length)return true;
        return after.count>length&&after.count-length==1&&exactInsert(rememberedField,{length,1},@"\n")==1;
    }
    return before.range.location>=0&&before.range.location<=before.count&&before.range.length>=0&&
        before.range.length<=before.count-before.range.location&&after.count>=length&&
        before.count-before.range.length==after.count-length;
}
static bool unchangedCaret(){
    auto a=beforeInsert,b=caret(rememberedField);
    return a.range.location==b.range.location&&a.range.length==b.range.length&&
        (a.count<0||a.count==b.count);
}
static bool pending(Token t){
    auto g=engine.session.gate;
    return finishing==t&&g.token==t&&g.phase==Issued&&!demo;
}
static bool straightQuote(NSString *text){
    static NSCharacterSet *straight=[NSCharacterSet characterSetWithCharactersInString:@"'\""];
    return [text rangeOfCharacterFromSet:straight].location!=NSNotFound;
}
static void confirm(Token t,int retry,NSString *candidate=nil,bool reviewed=false){
    if(!pending(t)||!cursor.confirmOnce(t,retry))return;
    if(attachment){settle(Hold,@"Check the emoji in Slack · Copy Last Transcript");return;}
    auto before=beforeInsert;
    CFIndex length=payload.length;
    if(!priorAmbiguous&&!deliveryInterrupted()&&before.range.location>=0&&before.range.length>=0&&length>0&&before.range.location<=LONG_MAX-length&&same()&&!secure(rememberedField)){
        Caret after=caret(rememberedField);
        bool moved=after.range.location==before.range.location+length&&!after.range.length;
        bool matches=countMatches(before,after,length);
        NSString *next=nil;
        int mismatch=0;
        int echo=moved&&matches?observe(length,candidate,&next,mismatch):-1;
        if(lateQuotes&&!reviewed&&(echo==1||next)&&straightQuote(next?:candidate?:rendered?:payload)){
            if(retry>0){later(.170,^{confirm(t,retry-1,next?:candidate,true);});return;}
        }else if(echo==1&&same()&&!secure(rememberedField)&&!deliveryInterrupted()){
            if(pending(t)){diagnostics::current.delivery=rendered||candidate?16:15;settle(Done);}
            return;
        }
        if(echo!=-2&&retry>0){later(next?.006:.04,^{confirm(t,retry-1,next?:candidate,reviewed);});return;}
    }
    if(pending(t))settle(Hold,@"Insertion unconfirmed · Copy Last Transcript");
}
static NSRange portion(NSString *text,NSUInteger pos){
    NSUInteger n=std::min<NSUInteger>(16,text.length-pos);
    while(n>1&&pos+n<text.length&&[text characterAtIndex:pos+n-1]==' ')--n;
    NSRange span=[text rangeOfComposedCharacterSequencesForRange:NSMakeRange(pos,n)];
    if(span.length>32){
        auto last=[text rangeOfComposedCharacterSequenceAtIndex:pos+n-1];
        if(last.location>pos)span.length=last.location-pos;
    }
    return span;
}
static bool fits(NSString *text,NSUInteger *last=nullptr){
    for(NSUInteger pos=0;pos<text.length;){
        auto span=portion(text,pos);
        if(!span.length||span.length>32||span.location!=pos)return false;
        if(last)*last=pos;
        pos=NSMaxRange(span);
    }
    return true;
}
static NSUInteger firstAttachment(NSString *text){
    if([text canBeConvertedToEncoding:NSASCIIStringEncoding])return NSNotFound;
    static NSRegularExpression *pattern=[NSRegularExpression regularExpressionWithPattern:
        @"\\p{Emoji_Presentation}|\\p{Emoji}\\x{FE0F}|[0-9#*]\\x{20E3}" options:0 error:nil];
    if(!pattern)return 0;
    return [pattern rangeOfFirstMatchInString:text options:0 range:NSMakeRange(0,text.length)].location;
}
static bool stillReady(bool first){
    if(!same())return false;
    if(secure(rememberedField)){refusal(6);return false;}
    if(first&&!unchangedCaret()){refusal(11);return false;}
    if(deliveryInterrupted()){refusal(11);return false;}
    return true;
}
static void post(Token,NSString*,NSUInteger);
static void dispatchPart(Token t,NSString *text,NSUInteger pos,unsigned round,NSString *candidate=nil){
    if(!pending(t)||payload!=text||!cursor.inspect(t,pos,round))return;
    auto &s=engine.session;
    bool trusted=AXIsProcessTrusted();
    if(!trusted){refusal(1);settle(Hold,[@"Allow " stringByAppendingString:controlName()]);return;}
    bool missing=false,match=same(&missing),locked=secure(rememberedField);
    if(!pos&&missing&&!locked&&round<3&&stopCaret.range.location>=0&&stopCaret.range.length>=0&&
       stopCaret.range.location<=stopCaret.count&&stopCaret.range.length<=stopCaret.count-stopCaret.range.location&&
       inputActivity()==stopActivity){
        later(round==0?.006:.024,^{dispatchPart(t,text,pos,round+1);});return;
    }
    if(!permit(s.gate,t,finishing,trusted,match,!panel.visible&&!panel.keyWindow,locked,text.length!=0,!s.incomplete)){
        if(match)refusal(locked?6:s.incomplete?7:12);
        settle(Hold,@"No matching input · Copy Last Transcript");return;
    }
    if(deliveryInterrupted()){refusal(11);settle(Hold,@"Input changed · Copy Last Transcript");return;}
    if(pos==0){
        rendered=nil;webQuotes=lateQuotes=attachment=false;
        auto ax=(__bridge AXUIElementRef)rememberedField;
        AXUIElementSetMessagingTimeout(ax,.12);
        beforeInsert=caret(rememberedField);
        if(stopCaret.range.location>=0&&(stopCaret.range.location!=beforeInsert.range.location||stopCaret.range.length!=beforeInsert.range.length||(stopCaret.count>=0&&stopCaret.count!=beforeInsert.count))){
            refusal(11);settle(Hold,@"Focus changed · Copy Last Transcript");return;
        }
        CFIndex start=beforeInsert.range.location,n=text.length;
        priorAmbiguous=start<0||n<=0||start>LONG_MAX-n||beforeInsert.count<0||
            (beforeInsert.count>=start+n&&exactInsert(rememberedField,CFRangeMake(start,n),text)!=0);
        if(!pending(t)||payload!=text)return;
        Boolean writable=false;
        auto access=AXUIElementIsAttributeSettable(ax,kAXSelectedTextAttribute,&writable);
        bool web=webField(rememberedField);
        paragraph=false;
        if(web&&(stopCaret.range.location<0||stopCaret.range.length<0||beforeInsert.count<0)){
            refusal(11);settle(Hold,@"No insertion point · Copy Last Transcript");return;
        }
        if(web&&start==0&&!beforeInsert.range.length&&beforeInsert.count==1){
            int line=exactInsert(rememberedField,{0,1},@"\n");
            if(line<0||(line==1&&!blankParagraph(rememberedField))){
                refusal(0);settle(Hold,@"No verified insertion point · Copy Last Transcript");return;
            }
            paragraph=line==1;
        }
        if(access==kAXErrorSuccess&&writable&&!web){
            if(!stillReady(true)){settle(Hold,@"Focus changed · Copy Last Transcript");return;}
            diagnostics::current.delivery=14;
            auto err=AXUIElementSetAttributeValue(ax,kAXSelectedTextAttribute,(__bridge CFStringRef)text);
            if(err==kAXErrorSuccess){
                if(!cursor.advance(t,0,text.length))return;
                if(takeClock.token==t)takeClock.handed=CACurrentMediaTime();
                confirm(t,3);return;
            }
            if(err!=kAXErrorAttributeUnsupported&&err!=kAXErrorNotImplemented){
                settle(Hold,@"Input unavailable · Copy Last Transcript");return;
            }
            diagnostics::current.delivery=-1;
        }else if(access!=kAXErrorSuccess&&access!=kAXErrorAttributeUnsupported&&access!=kAXErrorNotImplemented){
            refusal(8);settle(Hold,@"Input unavailable · Copy Last Transcript");return;
        }
        id role=readAX(rememberedField,kAXRoleAttribute);
        webQuotes=web&&[role isEqual:NSAccessibilityTextAreaRole];
        lateQuotes=webQuotes&&slackComposer();
        bool input=[role isEqual:NSAccessibilityTextAreaRole]||[role isEqual:NSAccessibilityTextFieldRole]||[role isEqual:NSAccessibilityComboBoxRole];
        if(!input||[text rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound){
            refusal(input?10:9);
            settle(Hold,@"Choose a text input · Copy Last Transcript");return;
        }
        NSUInteger lastPart=0;
        if(!fits(text,&lastPart)){refusal(10);settle(Hold,@"Use Copy Last Transcript");return;}
        if(lateQuotes){
            auto first=firstAttachment(text);
            if(first<lastPart){
                refusal(10);settle(Hold,@"Slack converts emoji to images · Use Copy Last Transcript");return;
            }
            attachment=first!=NSNotFound;
        }
        if(NSMaxRange(portion(text,0))<text.length&&(start<0||start>LONG_MAX-n||beforeInsert.range.length<0||
            start>beforeInsert.count||beforeInsert.range.length>beforeInsert.count-start)){
            refusal(11);settle(Hold,@"No insertion point · Copy Last Transcript");return;
        }
    }else{
        auto before=beforeInsert;
        auto after=caret(rememberedField);
        auto len=CFIndex(pos);
        bool moved=before.range.location>=0&&before.range.location<=LONG_MAX-len&&after.range.location==before.range.location+len&&after.range.length==0;
        bool matches=countMatches(before,after,len);
        NSUInteger prev=cursor.previous;
        int mismatch=0;
        NSString *next=nil;
        int prefix=prev<pos&&moved&&matches?observe(len,candidate,&next,mismatch):-1;
        bool echoed=prefix==1;
        if(!echoed){
            bool slow=after.range.location<0||(prev==0&&after.range.location==before.range.location&&after.range.length==before.range.length)||
                      (prev>0&&before.range.location<=LONG_MAX-CFIndex(prev)&&after.range.location==before.range.location+CFIndex(prev)&&!after.range.length);
            if(prefix!=-2&&(round<3||(round<6&&(slow||next)))&&(slow||moved)){
                later(next||round==0?.006:round==1?.024:.04,^{dispatchPart(t,text,pos,round+1,next?:candidate);});return;
            }
            if(pending(t)){
                diagnostics::current.partialStage=after.range.location<0?13:slow?14:!moved?15:!matches?16:prefix==-1?17:mismatch?19+mismatch:18;
                settle(Hold,@"Partial insertion · Copy Last Transcript");
            }
            return;
        }
        if(paragraph){
            beforeInsert.count=after.count-len;
            paragraph=false;
        }
    }
    if(!pending(t)||payload!=text)return;
    if(!stillReady(!pos)){settle(Hold,@"Focus changed · Copy Last Transcript");return;}
    if(pos){
        auto live=caret(rememberedField);
        if(live.count<0&&round<6&&live.range.location==beforeInsert.range.location+CFIndex(pos)&&!live.range.length){
            later(.006,^{dispatchPart(t,text,pos,round+1,candidate);});return;
        }
        if(live.range.location!=beforeInsert.range.location+CFIndex(pos)||live.range.length||
           !countMatches(beforeInsert,live,pos)){
            diagnostics::current.partialStage=19;
            settle(Hold,@"Partial insertion · Copy Last Transcript");return;
        }
        if(candidate)rendered=[candidate stringByAppendingString:[text substringFromIndex:pos]];
    }
    NSRange span=portion(text,pos);
    if(!span.length||span.length>32||span.location!=pos){refusal(10);settle(Hold,@"Use Copy Last Transcript");return;}
    UniChar buf[32];[text getCharacters:buf range:span];
    bool quotes=false;
    if(webQuotes)for(NSUInteger i=0;i<span.length;i++)quotes|=buf[i]=='\''||buf[i]=='"';
    auto dn=CGEventCreateKeyboardEvent(nullptr,0,true);
    auto up=CGEventCreateKeyboardEvent(nullptr,0,false);
    if(!dn||!up){
        if(dn)CFRelease(dn);if(up)CFRelease(up);refusal(10);settle(Hold,@"Use Copy Last Transcript");return;
    }
    if(!pending(t)||payload!=text||deliveryInterrupted()){
        CFRelease(dn);CFRelease(up);
        if(pending(t)){refusal(11);settle(Hold,@"Input changed · Copy Last Transcript");}
        return;
    }
    diagnostics::current.delivery=NSMaxRange(span)==text.length?14:13;
    diagnostics::current.partialStage=diagnostics::current.delivery==13?0:-1;
    for(auto e:{dn,up}){
        CGEventSetFlags(e,0);
        CGEventKeyboardSetUnicodeString(e,span.length,buf);
        CGEventPostToPid(target.processIdentifier,e);CFRelease(e);
    }
    if(!cursor.advance(t,pos,NSMaxRange(span)))return;
    if(NSMaxRange(span)==text.length){
        if(takeClock.token==t)takeClock.handed=CACurrentMediaTime();
        later(quotes?.060:.024,^{confirm(t,3);});
    }
    else later(.006,^{post(t,text,NSMaxRange(span));});
}

static void post(Token t,NSString *text,NSUInteger pos){
    if(pending(t)&&payload==text&&cursor.take(t,pos,text.length))dispatchPart(t,text,pos,0);
}
