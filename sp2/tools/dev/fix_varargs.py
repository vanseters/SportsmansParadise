# Insert (LPCTSTR) casts where a CString is passed through "..." (MSVC passes its pointer).
import re,subprocess,sys
def expr_start(s,i):
    # walk left over a postfix expression chain ending just before/at i
    j=i
    while True:
        k=j
        while k>0 and (s[k-1].isalnum() or s[k-1]=='_'): k-=1
        if k>=2 and s[k-2:k]=='->': j=k-2; continue
        if k>=1 and s[k-1]=='.': j=k-1; continue
        if k>=2 and s[k-2:k]=='::': j=k-2; continue
        if k>=1 and s[k-1] in ')]':
            close=s[k-1]; openc='(' if close==')' else '['; depth=0; m=k-1
            while m>=0:
                if s[m]==close: depth+=1
                elif s[m]==openc:
                    depth-=1
                    if depth==0: break
                m-=1
            j=m; continue
        return k
for f in sys.argv[1:]:
    for it in range(10):
        out=subprocess.run(['/tmp/cc.sh',f],capture_output=True,text=True).stdout
        errs=[(int(a),int(b)) for a,b in re.findall(r"game/%s:(\d+):(\d+): error: cannot pass object of non-trivial type 'CString' through variadic"%re.escape(f),out)]
        if not errs: break
        p='/home/claude/port/game/'+f
        lines=open(p,encoding='latin1').read().split('\n')
        for ln,col in sorted(set(errs),reverse=True):
            s=lines[ln-1]; c=col-1
            # find the end of the token at c then walk left to the expression start
            e=c
            while e<len(s) and (s[e].isalnum() or s[e]=='_'): e+=1
            st=expr_start(s,e)
            lines[ln-1]=s[:st]+'(LPCTSTR)'+s[st:]
        open(p,'w',encoding='latin1').write('\n'.join(lines))
