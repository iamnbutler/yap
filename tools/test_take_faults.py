import os, pathlib, shutil, subprocess, tempfile

root = pathlib.Path.cwd()
with tempfile.TemporaryDirectory(dir="build") as work:
    path = pathlib.Path(work).resolve()
    for pattern in ("*.hpp", "*.h", "main.mm"):
        for source in (s for d in ("src", "tests") for s in (root/d).glob(pattern)):
            shutil.copy(source, path)
    def change(file, before, after):
        source = path / file
        text = source.read_text()
        assert text.count(before) == 1, before
        source.write_text(text.replace(before, after))

    change("diagnostics.hpp", "namespace diagnostics {", '''namespace diagnostics {
static bool mutant(const char *name){auto value=getenv("YAP_FIXTURE_FAULT");return value&&!strcmp(value,name);}''')
    change("diagnostics.hpp", "list[found-rows.begin()]=d;", '''if(mutant("order")){
        [list removeObjectAtIndex:found-rows.begin()];[list insertObject:d atIndex:0];
    }else list[found-rows.begin()]=d;''')
    change("diagnostics.hpp", "if(count!=[d count]", 'if((!mutant("marker")&&count!=[d count])')
    change("diagnostics.hpp", "list.count>32", 'list.count>(mutant("wrap")?31:32)')
    change("diagnostics.hpp", 'if(![prefs boolForKey:@"DebugTakes"]||r.startUnixMs<=[prefs integerForKey:@"StatsCutoff"])return;', '''if(!mutant("disable")&&(![prefs boolForKey:@"DebugTakes"]||r.startUnixMs<=[prefs integerForKey:@"StatsCutoff"]))return;''')
    change("diagnostics.hpp", "[prefs removeObjectForKey:key]", 'if(!mutant("clear"))[prefs removeObjectForKey:key]')
    change("diagnostics.hpp", "    setup([[NSUserDefaults alloc]initWithSuiteName:name]);", '''    struct Clean{NSString *name;~Clean(){flush();[prefs removePersistentDomainForName:name];}} clean{name};
    setup([[NSUserDefaults alloc]initWithSuiteName:name]);''')
    change("main.mm", 'if(argc>=2&&!strcmp(argv[1],"--takes"))', '''if(argc==2&&!strcmp(argv[1],"--fault-check"))return diagnostics::check();
        if(argc>=2&&!strcmp(argv[1],"--takes"))''')
    change("tape.hpp", "return startSpeech(n,contour,", '''if(typing&&getenv("YAP_FIXTURE_FAULT")&&!strcmp(getenv("YAP_FIXTURE_FAULT"),"burst"))return contour&1;
        return startSpeech(n,contour,''')
    obj=path/"host.o"
    subprocess.run(["clang++","-std=c++23","-fobjc-arc","-O2","-mmacosx-version-min=26.0","-c",path/"main.mm","-o",obj],check=True)
    app=path/"Yap.app"
    shutil.copytree("build/Yap.app",app)
    exe=app/"Contents/MacOS/yap"
    frameworks="MetalKit Metal QuartzCore AppKit AVFoundation Carbon ApplicationServices Security LocalAuthentication CoreML Accelerate"
    subprocess.run(["swiftc","-target",os.uname().machine+"-apple-macos26.0",obj,"build/speech.o","-lc++",*[v for fw in frameworks.split() for v in ("-framework",fw)],"-o",exe],check=True)
    subprocess.run(["codesign","--force","-s","-","--entitlements","assets/audio.plist",app],check=True)
    for fault,status in (("",0),("marker",243),("wrap",242),("disable",254),("clear",255),("order",215),("burst",211)):
        command=["sh","tests/replay.sh",exe] if fault in ("order","burst") else [exe,"--fault-check"]
        result=subprocess.run(command,env=dict(os.environ,YAP_FIXTURE_FAULT=fault))
        assert result.returncode==status,(fault,result.returncode,status)
        print(fault or "control",status,flush=True)
