# Dev helper: builds the string table from TH2.rc and resource.h (the prep tool does the same in C++).
import re,sys
rc=open(sys.argv[1],encoding='latin-1').read().replace('\r\n','\n'); hdr=open(sys.argv[2],encoding='latin-1').read()
ids={m.group(1):int(m.group(2),0) for m in re.finditer(r'#define\s+(\w+)\s+(0x[0-9a-fA-F]+|\d+)',hdr)}
ids.update({'AFX_IDS_APP_TITLE':0xE000,'AFX_IDS_IDLEMESSAGE':0xE001})
out=[]
for blk in re.finditer(r'STRINGTABLE[^\n]*\nBEGIN(.*?)\nEND',rc,re.S):
    for m in re.finditer(r'^\s*(\w+)\s*,?\s*((?:"(?:[^"]|"")*"[ \t]*)+)',blk.group(1),re.M):
        name=m.group(1)
        if name not in ids: continue
        s=''.join(re.findall(r'"((?:[^"]|"")*)"',m.group(2))).replace('""','"')
        out.append((ids[name],s))
def cesc(s):
    r=''
    for ch in s:
        o=ord(ch)
        if ch=='\\': r+='\\\\' if False else '\\'  # rc escapes (\n, \t) are kept as C escapes
        elif ch=='"': r+='\\"'
        elif o<32 or o>126: r+='\\%03o'%o
        else: r+=ch
    return r
with open(sys.argv[3],'w') as f:
    f.write('// Generated from TH2.rc\n#include <stddef.h>\nstruct StringEntry { unsigned id; const char* text; };\n')
    f.write('extern const StringEntry g_sp2StringTable[] = {\n')
    for i,s in out: f.write('    {%d, "%s"},\n'%(i,cesc(s)))
    f.write('};\nextern const int g_sp2StringCount = %d;\n'%len(out))
print(len(out))
