#import <AppKit/AppKit.h>
#import <mach/mach_time.h>
#import <libproc.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <vector>
struct Sample{
    rusage_info_v0 r{};
    uint64_t stamp;
    bool visible=false,input=false;
};
int main(int argc,const char **argv){
    @autoreleasepool{
        int n=argc>1?atoi(argv[1]):60;
        if(n<5||n>3600)return 2;
        NSString *path=@"/Applications/Yap.app";
        auto list=[NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.iamnbutler.yap"];
        pid_t pid=0;
        for(NSRunningApplication *app in list)if([app.bundleURL.path isEqual:path]){
            if(pid)return 3;
            pid=app.processIdentifier;
        }
        if(!pid)return 4;
        mach_timebase_info_data_t scale;mach_timebase_info(&scale);
        auto snap=[&](){
            Sample v;
            id info=CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly|kCGWindowListExcludeDesktopElements,kCGNullWindowID));
            for(NSDictionary *w in (NSArray *)info)if([w[(__bridge NSString*)kCGWindowOwnerPID] intValue]==pid&&
                [w[(__bridge NSString*)kCGWindowBounds][@"Width"] doubleValue]>180)v.visible=true;
            v.input=CGEventSourceSecondsSinceLastEventType(kCGEventSourceStateHIDSystemState,kCGAnyInputEventType)<1.025;
            if(proc_pid_rusage(pid,RUSAGE_INFO_V0,(rusage_info_t *)&v.r)<0)exit(5);
            v.stamp=mach_absolute_time();return v;
        };
        auto start=snap(),a=start;
        printf("pid=%d ticks=%u/%u version=%s\n",pid,scale.numer,scale.denom,[[NSBundle bundleWithPath:path].infoDictionary[@"CFBundleShortVersionString"] UTF8String]);
        fflush(stdout);
        double factor=double(scale.numer)/scale.denom/1.e9;
        int bins[3]={};
        double walls[3]={},cpus[3]={};
        uint64_t intr[3]={},pkg[3]={};
        int cooling=start.visible?3:0;
        for(int j=1;j<=n;++j)@autoreleasepool{
            mach_wait_until(start.stamp+uint64_t(j/factor));
            auto b=snap();
            if(a.r.ri_proc_start_abstime!=b.r.ri_proc_start_abstime||memcmp(a.r.ri_uuid,b.r.ri_uuid,16))return 6;
            if(a.visible||b.visible)cooling=3;
            int bucket=cooling?2:int(b.input);
            if(cooling)--cooling;
            double span=(b.stamp-a.stamp)*factor;
            double cpu=(b.r.ri_user_time-a.r.ri_user_time+b.r.ri_system_time-a.r.ri_system_time)*factor;
            auto wake=b.r.ri_interrupt_wkups-a.r.ri_interrupt_wkups;
            auto deep=b.r.ri_pkg_idle_wkups-a.r.ri_pkg_idle_wkups;
            bins[bucket]++;walls[bucket]+=span;cpus[bucket]+=cpu;intr[bucket]+=wake;pkg[bucket]+=deep;
            printf("%d group=%d sec=%.5f cpu_ms=%.5f interrupt=%llu package=%llu footprint_mb=%.1f rss_mb=%.1f\n",j,bucket,span,1000*cpu,wake,deep,b.r.ri_phys_footprint/1048576.,b.r.ri_resident_size/1048576.);
            fflush(stdout);a=b;
        }
        for(int k=0;k<3;k++)if(bins[k])
            printf("group=%d n=%d wall=%.3fs cpu=%.4fms average=%.5f%% interrupt=%llu package=%llu\n",k,bins[k],walls[k],cpus[k]*1000,100*cpus[k]/walls[k],intr[k],pkg[k]);
        return bins[0]+bins[1]>0?0:7;
    }
}
