#pragma once
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/mman.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
namespace recovery {
static NSString *root,*warning;
static NSUserDefaults *prefs;
static bool enabled;
static std::atomic<unsigned> generation;
static auto io=dispatch_queue_create("Yap recovery",DISPATCH_QUEUE_SERIAL);
static void refresh();
static void interrupt();
static void issue(NSString *why){
    dispatch_async(dispatch_get_main_queue(),^{warning=why;refresh();});
}
constexpr size_t cap=128<<20;
static std::atomic<size_t> allocated;
static std::atomic<int> pending;
struct Clip {
    long long key,stamp;
    unsigned epoch=generation.load(),rate=0;
    size_t bytes=0;
    void *pcm=mmap(nullptr,cap,PROT_READ|PROT_WRITE,MAP_ANON|MAP_PRIVATE,-1,0);
    Clip(long long k):key(k),stamp(diagnostics::wall()){++pending;}
    ~Clip(){if(pcm!=MAP_FAILED)munmap(pcm,cap);allocated-=bytes;--pending;}
};
static std::shared_ptr<Clip> current;
static void arm(long long key,bool eligible){
    current.reset();
    if(!enabled||!eligible)return;
    if(pending>=16){issue(@"Audio not saved · Writer busy");return;}
    if(key<=0){arc4random_buf(&key,sizeof key);key=(key&0x3fffffffffffffffLL)|0x4000000000000000LL;}
    current=std::make_shared<Clip>(key);
}
static void append(std::span<const float> x,double rate){
    if(!current)return;
    auto &c=*current;
    size_t n=x.size_bytes();
    if(c.pcm==MAP_FAILED||rate<8000||rate>384000||floor(rate)!=rate||(c.rate&&rate!=c.rate)||n>cap-c.bytes||allocated.load()+n>2*cap){
        current.reset();issue(@"Audio not saved · Check input rate or length");return;
    }
    c.rate=rate;allocated+=n;
    memcpy((char*)c.pcm+c.bytes,x.data(),n);c.bytes+=n;
}
struct Wave {
    char riff[4]={'R','I','F','F'};
    uint32_t length;
    char fmt[8]={'W','A','V','E','f','m','t',' '};
    uint32_t size=16;
    uint16_t type=3,channels=1;
    uint32_t rate,speed;
    uint16_t align=4,bits=32;
    char data[4]={'d','a','t','a'};
    uint32_t bytes;
    Wave(unsigned r,unsigned n):length(n+36),rate(r),speed(r*4),bytes(n){}
};
static_assert(sizeof(Wave)==44);
static NSString *location(){
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/com.iamnbutler.yap.Recovery"];
}
struct FD{
    int f;
    ~FD(){if(f>=0)close(f);}
};
static bool safe(int f,bool dir){
    struct stat s{};
    return !fstat(f,&s)&&s.st_uid==geteuid()&&!(s.st_mode&077)&&(dir?S_ISDIR(s.st_mode):S_ISREG(s.st_mode)&&s.st_nlink==1);
}
static NSString *name(long long seq,long long stamp,long long key){
    return [NSString stringWithFormat:@"%019lld-%019lld-%019lld.wav",seq,stamp,key];
}
struct Vault{
    FD dir{-1};
    NSMutableArray<NSString*> *rows=[NSMutableArray array];
    bool openRoot(bool writer){
        auto parent=root.stringByDeletingLastPathComponent;
        FD p{open(parent.fileSystemRepresentation,O_RDONLY|O_DIRECTORY|O_NOFOLLOW_ANY|O_CLOEXEC)};
        struct statfs fs{};
        if(p.f<0||fstatfs(p.f,&fs)||!(fs.f_flags&MNT_LOCAL))return false;
        auto leaf=root.lastPathComponent.fileSystemRepresentation;
        if(writer&&mkdirat(p.f,leaf,0700)&&errno!=EEXIST)return false;
        int d=dir.f=openat(p.f,leaf,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        struct statfs volume{};
        if(!safe(d,true)||fstatfs(d,&volume)||memcmp(&fs.f_fsid,&volume.f_fsid,sizeof(fs.f_fsid))||flock(d,(writer?LOCK_EX:LOCK_SH)|LOCK_NB))return false;
        if(writer){
            NSURL *url=[NSURL fileURLWithPath:root isDirectory:YES];
            if(![url setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil])return false;
            if(unlinkat(d,".pending",0)&&errno!=ENOENT)return false;
        }
        DIR *stream=fdopendir(dup(d));
        if(!stream)return false;
        bool ok=true;
        while(true){
            errno=0;
            auto e=readdir(stream);
            if(!e){ok=!errno;break;}
            if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")||!strcmp(e->d_name,".DS_Store"))continue;
            long long a,b,c;
            if(e->d_namlen!=63||sscanf(e->d_name,"%19lld-%19lld-%19lld.wav",&a,&b,&c)!=3||a<=0||b<=0||c<=0||
               strcmp(name(a,b,c).UTF8String,e->d_name)||rows.count>=10){ok=false;break;}
            [rows addObject:@(e->d_name)];
        }
        closedir(stream);
        [rows sortUsingSelector:@selector(compare:)];
        return ok;
    }
    NSData *load(NSString *file,bool full){
        if(![rows containsObject:file])return nil;
        FD f{openat(dir.f,file.UTF8String,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC)};
        Wave w(0,0);
        if(!safe(f.f,false)||read(f.f,&w,44)!=44||!w.bytes||w.bytes%4||w.bytes>cap||w.rate<8000||w.rate>384000||
           lseek(f.f,0,SEEK_END)!=44+w.bytes)return nil;
        Wave expected(w.rate,w.bytes);
        if(memcmp(&w,&expected,44))return nil;
        NSMutableData *data=[NSMutableData dataWithLength:44+(full?w.bytes:0)];
        if(pread(f.f,data.mutableBytes,data.length,0)!=(ssize_t)data.length)return nil;
        return data;
    }
    bool erase(NSString *file){
        return [rows containsObject:file]&&!unlinkat(dir.f,file.UTF8String,0);
    }
    bool publish(const Clip &c){
        struct statfs fs{};
        int d=dir.f;
        if(fstatfs(d,&fs)||fs.f_bavail*uint64_t(fs.f_bsize)<c.bytes+(256<<20))return false;
        long long seq=[rows.lastObject longLongValue];
        if(seq==LLONG_MAX)return false;
        auto file=name(seq+1,c.stamp,c.key);
        FD f{openat(d,".pending",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600)};
        if(f.f<0)return false;
        Wave w(c.rate,c.bytes);
        if(safe(f.f,false)&&write(f.f,&w,44)==44&&write(f.f,c.pcm,c.bytes)==(ssize_t)c.bytes&&!fsync(f.f)&&
           c.epoch==generation&&(rows.count<10||erase(rows.firstObject))&&
           !renameatx_np(d,".pending",d,file.UTF8String,RENAME_EXCL))return true;
        unlinkat(d,".pending",0);return false;
    }
};
static NSArray *listing=@[];
static void scan(Vault &v,unsigned epoch){
    NSMutableArray *a=[NSMutableArray array];
    for(NSString *file in v.rows.reverseObjectEnumerator){
        NSData *head=v.load(file,false);
        auto w=(const Wave*)head.bytes;
        [a addObject:@[file,@(w?double(w->bytes)/4/w->rate:0.)]];
    }
    dispatch_async(dispatch_get_main_queue(),^{if(epoch==generation){listing=a;refresh();}});
}
static void stop(bool normal){
    auto c=std::exchange(current,{});
    if(!normal||!c)return;
    if(!c->bytes){issue(@"No microphone samples to save");return;}
    dispatch_async(io,^{@autoreleasepool{
        if(c->epoch!=generation)return;
        Vault v;
        if(!v.openRoot(true)||!v.publish(*c)){
            if(c->epoch==generation)issue(@"Audio not saved · Check free space and folder access");
            return;
        }
        scan(v,c->epoch);
    }});
}
static void update(bool clear=false,NSString *file=nil){
    if(clear){++generation;current.reset();listing=@[];}
    interrupt();
    unsigned epoch=generation;
    dispatch_async(io,^{@autoreleasepool{
        Vault v;
        if(!v.openRoot(true)){issue(@"Storage unavailable · Check folder access");return;}
        bool ok=true;
        for(NSString *row in v.rows.copy)if(clear||[file isEqual:row]){
            if(v.erase(row))[v.rows removeObject:row];else ok=false;
        }
        if(!ok)issue(@"Couldn’t delete audio · Check folder access");
        scan(v,epoch);
    }});
}
static void setup(NSUserDefaults *p,NSString *path){
    prefs=p;root=path;
    id setting=testing?[p objectForKey:@"KeepRawInputs"]:[p persistentDomainForName:@"com.iamnbutler.yap"][@"KeepRawInputs"];
    enabled=setting==(__bridge id)kCFBooleanTrue;
    if(enabled)update();
    else dispatch_async(io,^{
        struct stat s{};
        if(lstat(root.fileSystemRepresentation,&s)&&errno==ENOENT)return;
        Vault v;
        if(!v.openRoot(true)){issue(@"Storage unavailable · Check folder access");return;}
        for(NSString *row in v.rows)if(!v.erase(row))issue(@"Couldn’t delete audio · Check folder access");
    });
}
static int lookup(NSString *query,NSString **match=nullptr){
    if(!testing){
        if([NSUserDefaults.standardUserDefaults persistentDomainForName:@"com.iamnbutler.yap"][@"KeepRawInputs"]!=(__bridge id)kCFBooleanTrue)return 2;
        root=location();
    }
    Vault v;if(!v.openRoot(false))return 2;
    int slot=0;
    for(NSString *row in v.rows.reverseObjectEnumerator){
        auto key=[row substringWithRange:NSMakeRange(40,19)];
        if(!query||[query isEqual:@(slot).stringValue]||[key isEqual:query]){
            if(!v.load(row,false))return 3;
            if(match)*match=row;
            if(!testing)printf("%d %s %s\n",slot,key.UTF8String,[root stringByAppendingPathComponent:row].fileSystemRepresentation);
            if(query)return 0;
        }
        ++slot;
    }
    return query?1:0;
}
}
