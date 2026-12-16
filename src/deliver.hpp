#pragma once
static bool priorAmbiguous;
static bool unchangedCaret(){
    auto a=beforeInsert,b=caret(rememberedField);
    return a.range.location==b.range.location&&a.range.length==b.range.length&&
        (a.count<0||a.count==b.count);
}
static bool pending(Token t){
    auto g=engine.session.gate;
    return finishing==t&&g.token==t&&g.phase==Issued&&!demo;
}
static void confirm(Token t,int retry){
    if(!pending(t))return;
    auto before=beforeInsert;
    CFIndex length=payload.length;
    if(!priorAmbiguous&&before.range.location>=0&&before.range.length>=0&&length>0&&before.range.location<=LONG_MAX-length&&same()&&!secure(rememberedField)){
        Caret after=caret(rememberedField);
        bool moved=after.range.location==before.range.location+length&&!after.range.length;
        bool known=before.count>=0&&after.count>=0;
        bool matches=!known||(before.range.length<=before.count&&before.count-before.range.length==after.count-length);
        if(moved&&matches&&exactInsert(rememberedField,CFRangeMake(before.range.location,length),payload)==1){
            if(pending(t))settle(Done);
            return;
        }
        if(retry>0){later(.04,^{confirm(t,retry-1);});return;}
    }
    if(pending(t))settle(Hold,@"Insertion unconfirmed · Copy Last Transcript");
}
static NSRange portion(NSString *text,NSUInteger pos){
    NSUInteger n=std::min<NSUInteger>(16,text.length-pos);
    NSRange span=[text rangeOfComposedCharacterSequencesForRange:NSMakeRange(pos,n)];
    if(span.length>32){
        auto last=[text rangeOfComposedCharacterSequenceAtIndex:pos+n-1];
        if(last.location>pos)span.length=last.location-pos;
    }
    return span;
}
static bool fits(NSString *text){
    for(NSUInteger pos=0;pos<text.length;){
        auto span=portion(text,pos);
        if(!span.length||span.length>32||span.location!=pos)return false;
        pos=NSMaxRange(span);
    }
    return true;
}
static void post(Token,NSString*,NSUInteger);
static void dispatchPart(Token t,NSString *text,NSUInteger pos,unsigned round){
    if(!pending(t)||payload!=text||!cursor.inspect(t,pos,round))return;
    auto &s=engine.session;
    bool trusted=AXIsProcessTrusted();
    if(!trusted){settle(Hold,[@"Allow " stringByAppendingString:controlName()]);return;}
    if(!permit(s.gate,t,finishing,trusted,same(),!panel.visible&&!panel.keyWindow,secure(rememberedField),text.length!=0,!s.incomplete)){
        settle(Hold,@"No matching input · Copy Last Transcript");return;
    }
    if(pos==0){
        auto ax=(__bridge AXUIElementRef)rememberedField;
        AXUIElementSetMessagingTimeout(ax,.12);
        beforeInsert=caret(rememberedField);
        CFIndex start=beforeInsert.range.location,n=text.length;
        priorAmbiguous=start<0||n<=0||start>LONG_MAX-n||beforeInsert.count<0||
            (beforeInsert.count>=start+n&&exactInsert(rememberedField,CFRangeMake(start,n),text)!=0);
        if(!pending(t)||payload!=text)return;
        Boolean writable=false;
        auto access=AXUIElementIsAttributeSettable(ax,kAXSelectedTextAttribute,&writable);
        if(access==kAXErrorSuccess&&writable&&!webField(rememberedField)){
            if(!same()||secure(rememberedField)||!unchangedCaret()){settle(Hold,@"Focus changed · Copy Last Transcript");return;}
            auto err=AXUIElementSetAttributeValue(ax,kAXSelectedTextAttribute,(__bridge CFStringRef)text);
            if(err==kAXErrorSuccess){
                if(!cursor.advance(t,0,text.length))return;
                if(takeClock.token==t)takeClock.handed=CACurrentMediaTime();
                confirm(t,3);return;
            }
            if(err!=kAXErrorAttributeUnsupported&&err!=kAXErrorNotImplemented){
                settle(Hold,@"Input unavailable · Copy Last Transcript");return;
            }
        }else if(access!=kAXErrorSuccess&&access!=kAXErrorAttributeUnsupported&&access!=kAXErrorNotImplemented){
            settle(Hold,@"Input unavailable · Copy Last Transcript");return;
        }
        id role=readAX(rememberedField,kAXRoleAttribute);
        bool input=[role isEqual:NSAccessibilityTextAreaRole]||[role isEqual:NSAccessibilityTextFieldRole]||[role isEqual:NSAccessibilityComboBoxRole];
        if(!input||[text rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound||!same()){
            settle(Hold,@"Choose a text input · Copy Last Transcript");return;
        }
        if(!fits(text)){settle(Hold,@"Use Copy Last Transcript");return;}
        if(NSMaxRange(portion(text,0))<text.length&&(beforeInsert.range.location<0||beforeInsert.range.length<0)){
            settle(Hold,@"No insertion point · Copy Last Transcript");return;
        }
    }else{
        auto before=beforeInsert;
        auto after=caret(rememberedField);
        auto len=CFIndex(pos);
        bool moved=before.range.location>=0&&before.range.location<=LONG_MAX-len&&after.range.location==before.range.location+len&&after.range.length==0;
        bool counted=before.count>=0&&after.count>=0;
        bool matches=!counted||(before.range.length<=before.count&&before.count-before.range.length==after.count-len);
        NSUInteger prev=cursor.previous;
        bool echoed=prev<pos&&moved&&matches&&exactInsert(rememberedField,CFRangeMake(before.range.location+prev,pos-prev),[text substringWithRange:NSMakeRange(prev,pos-prev)])==1;
        if(!echoed){
            bool slow=after.range.location<0||(prev==0&&after.range.location==before.range.location&&after.range.length==before.range.length)||
                      (prev>0&&before.range.location<=LONG_MAX-CFIndex(prev)&&after.range.location==before.range.location+CFIndex(prev)&&!after.range.length);
            if(round<3&&(slow||moved)){later(.006,^{dispatchPart(t,text,pos,round+1);});return;}
            if(pending(t))settle(Hold,@"Partial insertion · Copy Last Transcript");
            return;
        }
    }
    if(!pending(t)||payload!=text)return;
    if(!same()||secure(rememberedField)||(!pos&&!unchangedCaret())){settle(Hold,@"Focus changed · Copy Last Transcript");return;}
    NSRange span=portion(text,pos);
    if(!span.length||span.length>32||span.location!=pos){settle(Hold,@"Use Copy Last Transcript");return;}
    UniChar buf[32];[text getCharacters:buf range:span];
    auto dn=CGEventCreateKeyboardEvent(nullptr,0,true);
    auto up=CGEventCreateKeyboardEvent(nullptr,0,false);
    if(!dn||!up){
        if(dn)CFRelease(dn);if(up)CFRelease(up);settle(Hold,@"Use Copy Last Transcript");return;
    }
    for(auto e:{dn,up}){
        CGEventSetFlags(e,0);
        CGEventKeyboardSetUnicodeString(e,span.length,buf);
        CGEventPostToPid(target.processIdentifier,e);CFRelease(e);
    }
    if(!cursor.advance(t,pos,NSMaxRange(span)))return;
    if(NSMaxRange(span)==text.length){
        if(takeClock.token==t)takeClock.handed=CACurrentMediaTime();
        later(.024,^{confirm(t,3);});
    }
    else later(.006,^{post(t,text,NSMaxRange(span));});
}

static void post(Token t,NSString *text,NSUInteger pos){
    if(pending(t)&&payload==text&&cursor.take(t,pos,text.length))dispatchPart(t,text,pos,0);
}
