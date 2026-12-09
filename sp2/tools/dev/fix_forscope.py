# Hoist MSVC6-style for-loop variables that are used after the loop.
import re,subprocess,sys
def errors(f):
    out=subprocess.run(['/tmp/cc.sh',f],capture_output=True,text=True).stdout
    res=[]
    for m in re.finditer(r"game/%s:(\d+):\d+: error: use of undeclared identifier '(\w+)'"%re.escape(f),out):
        res.append((int(m.group(1)),m.group(2)))
    return res
for f in sys.argv[1:]:
    for it in range(30):
        errs=errors(f)
        if not errs: break
        lines=open('/home/claude/port/game/'+f,encoding='latin1').read().split('\n')
        changed=False
        for ln,var in errs:
            for k in range(ln-2,-1,-1):
                m=re.search(r'for\s*\(\s*((?:unsigned\s+)?(?:int|long|short|UINT|DWORD|BYTE|POSITION|double|float))\s+%s\b'%var,lines[k])
                if m:
                    typ=m.group(1)
                    lines[k]=lines[k][:m.start()]+'%s %s; for ('%(typ,var)+var+lines[k][m.end():]
                    changed=True; break
            if changed: break
        if not changed: print(f,'unresolved',errs[:3]); break
        open('/home/claude/port/game/'+f,'w',encoding='latin1').write('\n'.join(lines))
