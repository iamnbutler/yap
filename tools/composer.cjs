const {app,BrowserWindow}=require('electron')
app.setPath('userData',process.argv[2])
app.whenReady().then(async()=>{
 let second
 const w=new BrowserWindow({width:450,height:350,webPreferences:{sandbox:true}})
 const html=`<style>body{font:17px system-ui;padding:15px}#box{border:1px solid #999;border-radius:8px;padding:10px}</style>Generated composer test<div id="root"><div id=box role=textbox aria-multiline=true contenteditable=true><p><br></p></div></div><input id=other><script>
 const box=document.getElementById("box");for(let i=0;i<16;i++){let a=document.createElement('div');a.setAttribute('role','group');box.replaceWith(a);a.append(box)}
 let attempts=0,changes=0,returns=0;
 document.onkeydown=e=>{if(e.key==='Enter')returns++}
 function reset(c){
 box.innerHTML=c==='k'?'<p>seed</p>':'<p><br></p>';if(c==='n'){box.innerHTML='<p style="white-space:pre-wrap"></p>';box.firstChild.textContent=String.fromCharCode(10)}
 if(c==='j')box.innerHTML='<p></p>'
 other.value='';box.focus();getSelection().collapse(box.firstChild,0);attempts=changes=returns=0
 if(c==='I'||c==='e'){box.firstChild.textContent="Draft old tail";getSelection().setBaseAndExtent(box.firstChild.firstChild,6,box.firstChild.firstChild,9)}
 box.onbeforeinput=e=>{
 attempts++;if(('L2'.includes(c)&&!changes)||(c==='R'&&changes===1)){let t=performance.now()+115;while(performance.now()<t){}}
 if(c==='Q')e.preventDefault()
 }
 box.oninput=()=>{changes++;
 if(c==='N'&&changes===2)box.firstChild.firstChild.replaceData(0,1,'!')
 if(c==='O')box.firstChild.firstChild.deleteData(3,1)
 if(c==='P')box.firstChild.firstChild.replaceData(3,1,'!')
 if(c==='W'){let n=box.firstChild.firstChild,i=n.data.indexOf("'");if(i>=0)n.replaceData(i,1,'\u2019')}
 if('X9'.includes(c)){let n=box.firstChild.firstChild,i=n.data.indexOf('"');if(i>=0)n.replaceData(i,1,i===8?'\u201C':'\u201D')}
 if('i5'.includes(c)&&changes===1){let n=box.firstChild.firstChild;n.replaceData(8,1,'\u201C');n.replaceData(14,1,'\u201D');getSelection().collapse(n,c==='i'?15:14)}
 if('JKvye01234'.includes(c)){
 const update=()=>{let n=box.firstChild.firstChild,i=n.data.indexOf("'");if(i>=0)n.replaceData(i,1,'\u2019')}
 if(c==='v')setTimeout(update,32);else update()
 if('34'.includes(c)&&changes===2)box.firstChild.firstChild.replaceData(6,1,c==='3'?"'":'!')
 }
 if(c==='Y'){let n=box.firstChild.firstChild,i=n.data.indexOf(' ');if(i>=0)n.replaceData(i,1,'\u00A0')}
 if(c==='Z'){let n=box.firstChild.firstChild,i=n.data.indexOf("'");if(i>=0)n.replaceData(i,1,'x')}
 if(c==='c'){let n=box.firstChild.firstChild,i=n.data.indexOf("'"),j=n.data.indexOf(' ');if(i>=0)n.replaceData(i,1,'\u2019');if(j>=0)n.replaceData(j,1,'\u00A0')}
 if(c==='M')box.normalize()
 if(c==='f')other.focus();if(c==='m')getSelection().collapse(box,0);if('uz'.includes(c))box.textContent='wrong'}
 return document.activeElement===box
 }
 function check(c){
 let expected='The generated composer receives this sample once.'
 if('ABCDEFGHILMNOPQRST'.includes(c))expected='We are using C++, and C++ works here.'
 if('UWZc'.includes(c))expected="We don't think it's ready yet."
 if(c==='V')expected='We don\u2019t think it\u2019s ready yet.'
 if('Xi9'.includes(c))expected='He said \u201Cready\u201D to begin now.'
 if('Wv12'.includes(c))expected="We don\u2019t think it\u2019s ready yet."
 if(c==='J')expected='We can\u2019t use this C++ and expect it to work.'
 if(c==='K')expected='We can\u2019t use blue for this example.'
 if(c==='y')expected='The last word is don\u2019t.'
 if(c==='e')expected='We don\u2019t ship C++ without checking every build.'
 if(c==='0')expected='I can\u2019t.'
 if('34'.includes(c))expected=(c==='3'?"We can't":"We can!t")+" erase earlier words whi"
 if(c==='Y')expected='We test spaces inside this box.'
 if(c==='B')expected='We are writing C++! Try C++ now.'
 if(c==='C')expected='C++ is great. Check the project.'
 if(c==='D')expected='Check this code (C++), please.'
 if(c==='E')expected='The ordinary sentence ends here.'
 if(c==='F')expected='Please build the C++ project and check the compiler.'
 if(c==='G')expected='C++ is the language we use for audio.'
 if(c==='H')expected='The new editor was written in C++.'
 if(c==='n')expected=String.fromCharCode(10)
 if(c==='s')expected='Short.'
 if(c==='a')expected=expected.slice(0,-1)+' Final'
 if(c==='l')expected=Array(6).fill(expected).join(' ')
 if('fmS'.includes(c))expected=expected.slice(0,16)
 if('uz'.includes(c))expected='wrong'
 if('xwdotgh78'.includes(c))expected=''
 if(c==='5')expected='He said \u201Cready\u201D'
 if(c==='k')expected='seed'
 let packets=0
 for(let pos=0;pos<expected.length;packets++){
 let end=Math.min(pos+16,expected.length)
 while(end>pos+1&&end<expected.length&&expected[end-1]===' ')end--
 pos=end
 }
 if(c==='I'||c==='e')expected='Draft '+expected+' tail'
 if(c==='N'){expected='!'+expected.slice(1,31);packets=2}
 if(c==='O'){expected=expected.slice(0,3)+expected.slice(4,16);packets=1}
 if(c==='P'){expected=expected.slice(0,3)+'!'+expected.slice(4,16);packets=1}
 if(c==='Y'){expected='We\u00A0test spaces i';packets=1}
 if(c==='Z'){expected='We donxt think i';packets=1}
 if(c==='c'){expected='We\u00A0don\u2019t think i';packets=1}
 if(c==='Q'){expected='';packets=0}
 if(attempts!==(c==='Q'?1:'nxwdotghk78'.includes(c)?0:packets))return false
 if(c==="l"&&box.textContent.length!==299)return false
 return box.textContent===expected&&!other.value&&!returns&&changes===('nxwdotghk78'.includes(c)?0:packets)
 }
 reset('b')
 </script>`
 await w.loadURL('data:text/html;charset=utf-8,'+encodeURIComponent(html))
 w.focus()
 w.webContents.focus()
 let last
 process.stdin.on('end',()=>app.quit()).on('data',async d=>{
 for(const c of d.toString()){
 if(c==='q')return app.quit()
 if(c==='!'){
 if(last==='w'){
 second=new BrowserWindow({width:260,height:120})
 await second.loadURL('data:text/html,<input autofocus>')
 second.focus()
 }else await w.webContents.executeJavaScript('do8'.includes(last)?'other.focus()':'getSelection().collapse(box.firstChild.firstChild,3)')
 await new Promise(resolve=>setTimeout(resolve,80))
 process.stdout.write('1');continue
 }
 if(c!=='r')last=c
 let ok=await w.webContents.executeJavaScript((c==='r'?'check':'reset')+'("'+last+'")')
 if(c==='r'&&'alILRUW'.includes(last)&&ok){
 const shot=await w.webContents.capturePage()
 require('fs').writeFileSync(process.argv[2]+'/'+(last==='L'?'delay-first':last==='R'?'delay-second':last==='U'?'contraction-plain':last==='W'?'contraction-smart':last)+'.png',shot.toPNG())
 }
 if(c==='r'&&last==='w')ok=ok&&await second.webContents.executeJavaScript("document.querySelector('input').value===''")
 process.stdout.write(ok?'1':'0')
 }
 })
 process.stdout.write('1')
})
