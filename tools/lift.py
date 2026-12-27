"""Offline Thumb-1 -> AMD64 COFF compiler for the supplied 3.1.2 build.
Run from GangstarWCH-PC. Does not require an assembler or executable heap.
"""
from pathlib import Path
from struct import pack, pack_into, unpack_from
from array import array
import io
from elftools.elf.elffile import ELFFile
from game_inputs import LIBRARY, PACKS, STOCK, apk_member
from runtime_assets import image_delta

out = Path('build')
out.mkdir(exist_ok=True)
so = apk_member(LIBRARY)
elf = ELFFile(io.BytesIO(so))
sec = elf.get_section_by_name
img = bytearray(0x4b0000)
for seg in elf.iter_segments():
    if seg['p_type'] == 'PT_LOAD':
        a = seg['p_vaddr']
        img[a:a+seg['p_filesz']] = seg.data()

def half(i): return unpack_from('<H',img,i)[0]
def word(i): return unpack_from('<I',img,i)[0]
def put(i,v): pack_into('<I',img,i,v&0xffffffff)
def i32(x): return pack('<I',x&0xffffffff)
def sx(n,bits): return (n^(1<<(bits-1)))-(1<<(bits-1))

# Link at guest VA zero. Page zero is inaccessible in the host reservation.
text = sec('.text')
start, end = text['sh_addr'], text['sh_addr']+text['sh_size']
tags = {end:'$d'}
for s in sec('.symtab').iter_symbols():
    a, n = s['st_value'], s.name
    if start <= a < end and n in ('$a','$t','$d'):
        if n == '$a' or a not in tags: tags[a] = n
dyn = list(sec('.dynsym').iter_symbols())
imports = [s.name for s in dyn if not s['st_value'] and s.name and s['st_info']['type']=='STT_FUNC']
imports += ['__aeabi_f2uiz']
# The data imports are backed by real objects in the host ABI region.
objects = {n:0x500000+0x1000*i for i,n in enumerate(
    ['__stack_chk_guard','__sF','_ctype_','_toupper_tab_','_tolower_tab_','__dso_handle'])}
# Host ABI word for SpawnPoint::canSpawn's shared population check.
spawnThreshold = 0x506000
# Nonzero only while the player fires from a vehicle with manual aim held.
aimedVehicle = 0x507300
# PlayerTest under manual aim control through the end of the current attack.
aimedPlayer = 0x507304
languageCount = 0x507308
# Application::_Draw, after beginScene2D has flushed the last world batch.
sceneEndSite = 0x2bbf8c
traps = {n:0x10000+4*i for i,n in enumerate(imports)}
def resolve(s):
    return s['st_value'] or objects.get(s.name) or traps[s.name]
plt = {}
for name in ('.rel.dyn','.rel.plt'):
    for ix,rel in enumerate(sec(name).iter_relocations()):
        a,t,s = rel['r_offset'],rel['r_info_type'],dyn[rel['r_info_sym']]
        if t == 23: continue
        assert t in (2,21,22)
        put(a,resolve(s)+(word(a) if t==2 else 0))
        if t==22: plt[sec('.plt')['sh_addr']+20+12*ix] = s.name
# Both the string loader and glyph preloader use this GOT entry. Move the
# language array beyond PT_LOAD, keeping the sentinel and SHEETS intact.
langs=0x4af000
assert all(seg['p_vaddr']+seg['p_memsz']<=langs for seg in elf.iter_segments() if seg['p_type']=='PT_LOAD')
assert word(0x4a0f64)==0x4a2a70 and word(0x4a2a8c)==0 and word(0x4a2a88)==0x427b54
img[langs:langs+28]=img[0x4a2a70:0x4a2a8c]
total = STOCK + len(PACKS)
put(langs+4*total,0)
put(0x4a0f64,langs)
location = langs + 4*(total+1)
labels = {}
for index, language in enumerate(PACKS, STOCK):
    put(langs+4*index,location)
    raw = language.extension.encode('ascii') + b'\0'
    labels[index] = location + len(raw)
    raw += language.label.encode('utf-8') + b'\0'
    assert location + len(raw) <= len(img)
    img[location:location+len(raw)] = raw
    location += len(raw)

with open(out/'imports.h','w') as h:
    print('#pragma once\nenum Import {',file=h)
    for name in imports: print('  I_'+name+',',file=h)
    print('  I_count\n};\nconstexpr const char* importNames[]={',file=h)
    for name in imports: print('  "'+name+'",',file=h)
    print('};',file=h)
    for name,a in objects.items(): print(f'constexpr unsigned obj{name}=0x{a:x};',file=h)
    print(f'constexpr unsigned spawnThreshold=0x{spawnThreshold:x};',file=h)
    print(f'constexpr unsigned aimedVehicle=0x{aimedVehicle:x};',file=h)
    print(f'constexpr unsigned aimedPlayer=0x{aimedPlayer:x};',file=h)
    print(f'constexpr unsigned languageCount=0x{languageCount:x}, languageTable=0x{langs:x};',file=h)
    print(f'constexpr unsigned languageCapacity={total};',file=h)
    print(f'constexpr unsigned endSceneResume=0x{(sceneEndSite+2)|1:x};',file=h)
    print('constexpr unsigned ctors=0x%x, ctorCount=%d;'%(sec('.init_array')['sh_addr'],sec('.init_array')['sh_size']//4),file=h)
    for s in dyn:
        if s.name.startswith('Java_'):
            print('constexpr unsigned %s=0x%x;'%('_'.join(s.name.split('_')[-2:]),s['st_value']),file=h)
    for name,a in [('textStart',start),('textEnd',end),('imageSize',len(img))]:
        print(f'constexpr unsigned {name}=0x{a:x};',file=h)

# r0-r7 in 32-bit x86 registers. Guest r8-r12 backed by CPU.r in memory.
# rbp=CPU*, r12=dispatch, r14=RAM. ecx/r11 are scratch. LR and SP stay live.
R = (0,2,3,6,7,8,9,10, -1,-1,-1,-1,-1,15,13,-1)
C,T,LR,SP,MEM = 1,11,13,15,14
FLAGS = 20 # CPU.flags at byte offset 80
code = bytearray()
emit = code.extend
def asm(h): emit(bytes.fromhex(h))
def rex(r,b,x=0,byte=False):
    p = 64|((r>>3)<<2)|((x>>3)<<1)|(b>>3)
    if p!=64 or byte: code.append(p)
def rr(op,d,s):
    rex(s,d)
    emit((op,192|((s&7)<<3)|(d&7)))
def mov(d,s):
    if d!=s: rr(0x89,d,s)
def imm(d,k):
    rex(0,d)
    code.append(0xb8+(d&7));emit(i32(k))
def alu(d,k,op):
    rex(0,d)
    m=192|(op<<3)|(d&7)
    if -128<=k<=127: emit((0x83,m,k&255))
    else: emit((0x81,m));emit(i32(k))
def ctx(r,n,load=True):
    rex(r,5);emit((0x8b if load else 0x89,0x45|((r&7)<<3),4*n))
def reg(n,temp):
    if R[n]!=-1: return R[n]
    if n==15: imm(temp,pc+4)
    else: ctx(temp,n)
    return temp
def write(n,s):
    if R[n]!=-1: mov(R[n],s)
    else: ctx(s,n,False)
def addr(r,base,index=None,disp=0,op=0x8d,size=4,signed=False):
    # 32-bit LEA wraps pointer arithmetic, host loads use a 64-bit SIB.
    b=base&7
    sib=index!=None or b==4
    if disp==0 and b!=5: mode=0
    elif -128<=disp<=127: mode=64
    else: mode=128
    if size==2 and op==0x89: code.append(0x66)
    rex(r,base,index or 0,size==1 and op==0x89 and r>=4)
    if op==0x8b and size<4: emit((15,(0xbe if signed else 0xb6)+(size==2)))
    else: code.append(0x88 if op==0x89 and size==1 else op)
    code.append(mode|((r&7)<<3)|(4 if sib else b))
    if sib: code.append((((index if index!=None else 4)&7)<<3)|b)
    if mode==64: code.append(disp&255)
    if mode==128: emit(i32(disp))
def mem(r,idx,off,ld,size=4,sign=False):
    addr(r,MEM,idx,off,0x8b if ld else 0x89,size,sign)
def markzero(r): rr(0x85,r,r)
def addflags(): code.append(0xf5) # x86 CF represents ARM borrow (!C)
def flags_live(after,limit):
    # Only elide flag preservation within a straight-line Thumb sequence.
    # ADC/SBC consume C, and branches can reach other flag consumers.
    for at in range(after,limit,2):
        x=half(at)
        if (0x1800<=x<0x2000 or 0x2800<=x<0x4000 or
                0x4240<=x<0x4300 or 0x4500<=x<0x4600):
            return False # ADD/SUB, CMP, NEG, CMN overwrite NZCV
        if x>=0xf000 or 0x4780<=x<0x4800:
            return False # BL/BLX: AAPCS does not pass flags between functions
        if (0x4140<=x<0x41c0 or 0x4700<=x<0x4780 or x>=0xd000 or
                0xbd00<=x<0xbe00 or (0x4400<=x<0x4700 and x&0x87==0x87)):
            break
    return True
def save_cv():
    asm('0f 90 c1 0f 92 c5') # seto cl; setc ch
def restore_cv(carry=True):
    # LAHF captures the new N/Z. Logical operations clear CF, so merge
    # the saved !C from CH. For shifts CF already holds the new !C.
    # ADD 127 overflows exactly when CL was 1. SAHF leaves OF alone.
    mov(T,0)
    asm('9f')
    if carry: asm('08 ec') # or ah,ch
    asm('80 c1 7f 9e')
    mov(0,T)
def update_nz(d):
    save_cv();markzero(d);restore_cv()
def short_jump(op):
    emit((op,0))
    return len(code)-1
def bind(pos):
    distance=len(code)-pos-1
    assert 0<=distance<=127
    code[pos]=distance
def add3(d,a,b,sub):
    if d==b and d!=a:
        if sub: mov(T,a);rr(0x29,T,b);mov(d,T)
        else: rr(1,d,a)
    else:
        mov(d,a);rr(0x29 if sub else 1,d,b)
    if not sub: addflags()

# One ABI transition for imports, JNI and the return sentinel. All game
# branches stay inside this section, including indirect virtual calls.
asm('53 55 56 57 41 54 41 55 41 56 41 57 48 89 cd 4c 8b 75 40 4c 8b 65 48')
for n,r in enumerate(R):
    if r>0: ctx(r,n)
ctx(C,0)
ctx(0,FLAGS)                      # LAHF in AH, overflow in AL
ctx(T,15)
enter=short_jump(0xeb)
# r11d = VA. Each aligned halfword maps to a pointer in an immutable table.
dispatch = len(code)
# The bounds check and Thumb bit removal must not change guest flags.
mov(C,0)
asm('9f 0f 90 c0')                       # lahf; seto al
bind(enter)
asm('41 81 fb 00 00 40 00')             # cmp r11d,0x400000
outside=short_jump(0x73)
asm('41 83 e3 fe 04 7f 9e')             # and r11d,-2; add al,127; sahf
mov(0,C)
asm('43 ff 24 9c')
bind(outside)
asm('04 7f 9e')
mov(0,C)
leave = len(code)
for n,r in enumerate(R):
    if r>=0: ctx(r,n,False)
ctx(T,15,False)
asm('9f 0f 90 c0 0f b7 c0')       # lahf; seto al; movzx eax,ax
ctx(0,FLAGS,False)
asm('41 5f 41 5e 41 5d 41 5c 5f 5e 5d 5b c3')
def jmp(off):
    code.append(0xe9);emit(i32(off-len(code)-4))
def bx(r):
    mov(T,r);jmp(dispatch)
offsets = array('I',[leave])*((end-start)//2)
fixups=[]
def branch(target,cond=None):
    if cond==None: code.append(0xe9)
    else: emit((15,0x80+cond))
    fixups.append((len(code),target));emit(b'\0'*4)
def soft(name):
    # Inline the high-frequency ARM EABI soft-float helpers with scalar SSE.
    name = name.removeprefix('__aeabi_')
    op={'fadd':0x58,'fsub':0x5c,'fmul':0x59,'fdiv':0x5e,'sqrtf':0x51}.get(name)
    if op:
        asm('66 0f 6e c0')
        if name!='sqrtf': asm('66 0f 6e ca')
        emit((0xf3,15,op,0xc0 if name=='sqrtf' else 0xc1))
        asm('66 0f 7e c0')
    elif name in ('fcmpeq','fcmplt','fcmple','fcmpgt','fcmpge'):
        asm('66 0f 6e c0 66 0f 6e ca 31 c0 0f 2e')
        code.append(0xc8 if name in ('fcmplt','fcmple') else 0xc1)
        if name=='fcmpeq': asm('0f 9b c1 0f 94 c0 20 c8')
        else: emit((15,0x93 if name.endswith('e') else 0x97,0xc0))
    elif name=='i2f': asm('f3 0f 2a c0 66 0f 7e c0')
    elif name=='ui2f': asm('f3 48 0f 2a c0 66 0f 7e c0')
    elif name=='f2iz':
        # CVTTSS2SI returns INT_MIN for all invalid inputs. Keep the raw
        # float in r0 so the host can distinguish overflow, NaN and -2^31.
        asm('66 0f 6e c0 f3 0f 2c c8')
        alu(C,0x80000000,7)
        normal=short_jump(0x75)
        imm(T,traps['__aeabi_f2iz']);jmp(leave)
        bind(normal)
        mov(0,C)
    else: return False
    return True
def shift_imm(d,k,kind):
    rex(0,d);emit((0xc1,192|(kind<<3)|(d&7),k))
def shift(d,a,k,kind,keep):
    mov(d,a)
    if k==0 and kind==4:
        if keep: update_nz(d)
        return
    if keep: asm('0f 90 c1') # seto cl
    if k==0: # LSR / ASR #32
        shift_imm(d,31,kind);k=1
    shift_imm(d,k,kind)
    if keep: addflags();restore_cv(carry=False)
def shift_reg(d,a,kind):
    # Thumb uses Rs[7:0]. Save !C for a zero count and V for all counts.
    mov(C,a)
    asm('41 0f 90 c3 0f 92 c5 84 c9') # seto r11b; setc ch; test cl,cl
    zero=short_jump(0x74)
    if kind!=1:
        asm('80 f9 20') # cmp cl,32
        small=short_jump(0x72)
        if kind!=7:
            exact=short_jump(0x74)
            imm(d,0) # logical shifts beyond 32 also shift out a zero
            bind(exact)
        shift_imm(d,31,kind)
        asm('b1 01') # finish a shift by 32 with a one-bit shift
        bind(small)
    rex(0,d);emit((0xd3,192|(kind<<3)|(d&7)))
    if kind==1:
        # ROR by a nonzero multiple of 32 still sets C to result[31].
        rex(0,d);emit((0x0f,0xba,0xe0|(d&7),31)) # bt d,31
    asm('0f 93 c5') # setnc ch
    bind(zero)
    asm('44 88 d9') # mov cl,r11b
    markzero(d);restore_cv()

# One 12-sheet row per language. Keep the style fields at +158..+167
# intact and append the extra rows at +168, expanding the sole allocation.
managerSize = 0x168 + 12*4*len(PACKS)
pack_access = {0x335404:0x5808, 0x335418:0x5808,  # loaded?
               0x33573a:0x589c, 0x335766:0x589c, 0x335782:0x505a, # unload
               0x335a32:0x5019, 0x335b9e:0x592b}  # load, getString
def thumb(x,limit=0):
    d,a,b=R[x&7],R[(x>>3)&7],R[(x>>6)&7]
    r=R[(x>>8)&7];k=x&255
    if pc in pack_access:
        assert x==pack_access[pc]
        addr(T,a,b)
        addr(C,T,disp=16)
        alu(a,0x158,7)                    # cmp row byte offset, 0x158
        asm('44 0f 43 d9')               # cmovae r11d, ecx
        mem(d,T,0,x&0x800)
    elif pc==0x2bc4e4:
        assert x==0x20b4
        imm(R[0],managerSize//2)
    elif pc in (0x3354fc,0x335544):
        assert x==0x1c20
        imm(T,0)
        for off in range(0x168,managerSize,4): mem(T,R[4],off,False)
        mov(R[0],R[4]);alu(R[0],0,0);addflags()
    elif pc in (0x335434,0x335cb0,0x335d7c):
        assert x in (0x2c07,0x2d07)
        addr(r,MEM,disp=languageCount,op=0x3b)
    elif pc==0x2d8aca:
        assert x==0x2107
        addr(R[1],MEM,disp=languageCount,op=0x8b)  # right arrow modulo
    elif pc==0x32ddee:
        # A profile from a localized build may outlive its language packs.
        assert x==0x68f1
        imm(T,0x30054);jmp(leave)
    elif pc==0x2cf786:
        # OptionLanguage now hosts General, including the tutorial toggle.
        assert x==0x2102
        imm(R[1],1)
    elif pc==0x2d3d26:
        # Finish Language::UpdateLocalization with both General rows.
        assert x==0xf109
        imm(LR,pc+5);imm(T,0x3004c);jmp(leave)
    elif pc==0x2d8a46:
        # Handle only tutorial clicks. Other events resume Language::OnEvent.
        assert x==0x6942
        imm(T,0x30050);jmp(leave)
    elif pc==0x2ce8c0:
        # OptionControls::Refresh used to select a touch-control editor.
        # The PC panel has four simultaneous rows and no page arrows.
        assert x==0xb570
        imm(T,0x3001c);jmp(leave)
    elif pc==0x2d3d48:
        assert x==0xb5f8
        imm(T,0x30020);jmp(leave)          # Controls::UpdateLocalization
    elif pc==0x2d7fb8:
        assert x==0xb5f0
        imm(T,0x30024);jmp(leave)          # Controls::OnEvent
    elif pc==0x2d4eea:
        # IGMenu::UpdateLocalization, immediately before clearFocus.
        assert x==0xf7f6
        imm(LR,pc+5);imm(T,0x30028);jmp(leave)
    elif pc in (0x2d709e,0x2d6f14,0x2d6fa2):
        # Include the fifth sidebar item when showing/hiding the sidebar
        # in the pause menu. The horizontal map bar stays at four buttons.
        assert x in (0x2c04,0x2f04)
        alu(r,5,7)
    elif pc==0x2d8b66:
        assert x==0x616f
        addr(T,MEM,disp=languageCount,op=0x8b)
        addr(T,T,disp=-1)
        mem(T,R[5],0x14,False)           # left arrow from English
    elif pc==0x2d8afe:
        # Several locales share the font01 filename with different outlines.
        # Use the original ClearFonts + preload path before updating labels.
        assert x==0x2800
        alu(R[0],0,7)
        branch(0x2d8b6a)
    elif pc==0x3909dc:
        # gameswf::texture_cache::reset can invalidate the region table
        # while the atlas is still locked. Reuse lock's empty-table clear
        # on this path too, before old pixels can bleed into new glyphs.
        assert x==0xd001 and half(0x3909ea)==0x6aab
        branch(0x3909e2,4)              # no mapped pixels: lock normally
        mem(R[3],R[5],0x28,True)         # region table
        branch(0x3909f0)
    elif pc==0x2d3cfe:
        # Never index past Language::s_languageIds. The selector must
        # display each autonym even with a different pack active.
        assert x==0x58d1
        for index, label in labels.items():
            alu(R[2],index*4,7)
            imm(R[0],label)
            branch(0x2d3d04,4)
        mov(R[0],R[6])
        addr(T,a,b);mem(d,T,0,True)
    elif pc==0x327fe0:
        # ScriptManager::checkScreenPress: consume a PC confirmation at the
        # point where Mission, ScriptManager or GSFailure actually wants one.
        assert x==0xb570
        imm(T,0x30018);jmp(leave)
    elif pc==0x32994c:
        # The PC cursor handles Skip separately. Keep the icon animation,
        # but don't consult a touch region before advancing the dialog.
        assert x==0x464a
        branch(0x32996c)
    elif pc==0x31f7d8:
        # FPSCamera::updateTouchInputs. PC scope motion and zoom have
        # already been delivered directly to the camera.
        assert x==0xb5f0
        bx(LR)
    elif pc in (0x313074,0x3139a4):
        # MiniMap::initializeZoomInfo starts both axes at their minimum.
        # Ignore zoomMinimap and updateZooming, leaving speed-based map
        # scale, tracking and the full-screen map independent of HUD size.
        assert x==(0xb570 if pc==0x313074 else 0xb5f0)
        bx(LR)
    elif pc==0x31404e:
        # MiniMap::draw2d ends with the resize handle after TargetMarker.
        assert x==0x23aa and half(0x314068)==0xb003
        branch(0x314068)
    elif pc==0x2ef6ea:
        # cmp r3, #20 / bgt. Keep the original signed branch, but read
        # the threshold from the host so both density controls can change.
        assert x==0x2b14
        addr(R[3],MEM,disp=spawnThreshold,op=0x3b)
    elif x<0x1800:
        shift(d,a,(x>>6)&31,(4,5,7)[x>>11],flags_live(pc+2,limit))
    elif x<0x2000:
        sub=x&512
        if x&1024:
            mov(d,a);v=(x>>6)&7
            alu(d,v,5 if sub else 0)
            if not sub: addflags()
        else: add3(d,a,b,sub)
    elif x<0x4000:
        op=(x>>11)&3
        if not op:
            imm(r,k)
            if flags_live(pc+2,limit): update_nz(r)
        else:
            alu(r,k,(0,7,0,5)[op])
            if op==2: addflags()
    elif x<0x4400:
        op=(x>>6)&15
        keep=op in (0,1,8,12,13,14,15) and flags_live(pc+2,limit)
        if keep: save_cv()
        if op in (0,1,8,10,11,12):
            if op!=11: rr({0:0x21,1:0x31,8:0x85,10:0x39,12:9}[op],d,a)
            if op==11: mov(T,d);rr(1,T,a);addflags()
        elif op in (2,3,4,7):
            shift_reg(d,a,{2:4,3:5,4:7,7:1}[op])
        elif op==5: addflags();rr(0x11,d,a);addflags()
        elif op==6: rr(0x19,d,a)
        elif op==9: mov(d,a);rex(0,d);emit((0xf7,0xd8|(d&7)))
        elif op==13: rex(d,a);emit((15,0xaf,192|((d&7)<<3)|(a&7)));markzero(d)
        elif op==14: mov(T,a);asm('41 f7 d3');rr(0x21,d,T)
        elif op==15: mov(d,a);rex(0,d);emit((0xf7,0xd0|(d&7)));markzero(d)
        else: raise ValueError(hex(x))
        if keep: restore_cv()
    elif x<0x4800:
        op=x>>8&3;n=(x&7)|((x>>4)&8);m=x>>3&15
        if op==3:
            mov(T,reg(m,T))
            if x&128: imm(LR,pc+3)
            bx(T)
        elif op==2:
            if n==m and n!=15: return
            v=reg(m,T)
            if n==15: bx(v)
            else: write(n,v)
        elif op==1: rr(0x39,reg(n,T),reg(m,C))
        else:
            u,v=reg(n,T),reg(m,C)
            if n==15: addr(T,u,v);bx(T)
            else: addr(u,u,v);write(n,u)
    elif x<0x5000:
        imm(r,word(((pc+4)&~3)+4*k))
    elif x<0x6000:
        op=x>>9&7
        addr(T,a,b);mem(d,T,0,op>=3,(4,2,1,1,4,2,1,2)[op],op in (3,7))
    elif x<0x9000:
        size=(4,1,2)[(x-0x6000)>>12]
        mem(d,a,((x>>6)&31)*size,x&0x800,size)
    elif x<0xa000: mem(r,SP,k*4,x&0x800)
    elif x<0xb000:
        if x&0x800: addr(r,SP,None,k*4)
        else: imm(r,((pc+4)&~3)+k*4)
    elif x<0xb100: addr(SP,SP,None,(x&127)*(-4 if x&128 else 4))
    elif x<0xd000:
        stack=x<0xc000
        assert not stack or (x&0xf600)==0xb400,hex(x)
        ld=x&0x800
        regs=[R[i] for i in range(8) if k&(1<<i)]
        if stack and x&256: regs.append(T if ld else LR)
        base=SP if stack else r
        count=4*len(regs)
        if stack and not ld: addr(SP,SP,None,-count)
        idx=base
        if ld and base in regs: mov(C,base);idx=C
        for i,z in enumerate(regs): mem(z,idx,4*i,ld)
        if not (stack and not ld or ld and base in regs): addr(base,base,None,count)
        if ld and T in regs: bx(T)
    elif x<0xe000:
        cond=(4,5,3,2,8,9,0,1,7,6,13,12,15,14)[(x>>8)&15]
        branch(pc+4+2*sx(k,8),cond)
    elif x<0xe800: branch(pc+4+2*sx(x&2047,11))
    elif 0xf000<=x<0xf800:
        y=half(pc+2)
        assert y&0xe800==0xe800
        target=pc+4+sx(x&2047,11)*4096+2*(y&2047)
        if not y&4096: target&=~3
        if pc in (0x2cf69c,0x2d00f8,0x2cf7ec):
            # Options::GotFocus / Notify and OptionControls::GotFocus.
            # Preserve the native listener, back stack and selection animation.
            expected,callback={0x2cf69c:(0x2d5e98,0x3002c),
                               0x2d00f8:(0x2d3a5c,0x30030),
                               0x2cf7ec:(0x2d5eb8,0x30034)}[pc]
            assert target==expected
            imm(LR,pc+5);imm(T,callback);jmp(leave)
            return
        if pc==0x2ece8a:
            # PlayerTest::attack calls acquireTarget even on repeated shots.
            # An empty sight or a released lock stays clear through the burst.
            assert target==0x2eb3dc and half(pc+4)==0x1c28
            addr(R[0],MEM,disp=aimedPlayer,op=0x3b)
            branch(pc+4,4)
        elif pc==0x2f1bb4:
            # Vehicle::shoot, player gun branch. Use the manual target or
            # the native forward shot if the center is clear. Unaimed shots
            # keep the original getAttackableTarget call.
            assert target==0x2eb0e4 and half(0x2f1f3c)==0x9b2f
            addr(R[0],MEM,disp=aimedVehicle,op=0x3b)
            branch(0x2f1f3c,4)
        imm(LR,pc+5)
        if target in plt:
            n=plt[target]
            if not soft(n): imm(T,traps[n]);jmp(leave)
        else: branch(target)
    else: raise ValueError((hex(pc),hex(x)))

# draw2d prologues and their normal early exits, before painting or tinting.
hudDrawEnd = {0x30fac6:0x30fb42,  # AnalogStick (walking and driving)
              0x317f7e:0x31813a,  # Wheel (also covers draw2dwoRotation)
              0x3157ce:0x31584a,  # SlideControl (steering and throttle)
              0x3121d4:0x312222}  # HudElement, shared by VirtualButton
order=sorted(tags)

# The game's Box2D stores its sweep bounds, proxies and pairs inline. The original
# 512 proxy slots can fill when the PC density settings and streamed geometry
# are both active. Resize every dependent array and offset before translation.
proxyCapacity, pairCapacity = 1024, 8192
proxyGrowth, pairGrowth = proxyCapacity - 512, pairCapacity - 4096
pairBufferShift = 12 * pairGrowth
pairHashShift = pairBufferShift + 4 * pairGrowth
proxyShift = pairHashShift + 2 * pairGrowth
xBoundsShift = proxyShift + 16 * proxyGrowth
yBoundsShift = xBoundsShift + 12 * proxyGrowth
queryShift = yBoundsShift + 12 * proxyGrowth
worldBoundsShift = queryShift + 2 * proxyGrowth

physicsLiterals = {0x1ff: proxyCapacity - 1, 0xfff: pairCapacity - 1,
                   0x1001: pairCapacity + 1}
for delta, oldOffsets in (
    (pairBufferShift, (0xc004, 0xc008, 0xc00c, 0xc010)),
    (pairBufferShift // 4, (0x3004,)),
    (pairHashShift, (0x10010, 0x10014)),
    (pairHashShift // 2, (0x8008,)),
    (proxyShift, (0x12012, 0x12014, 0x12018, 0x1201e, 0x12020)),
    (proxyShift // 2, (0x9008,)),
    (proxyShift // 16, (0x1201,)),
    (xBoundsShift, (0x14004, 0x1400a, 0x14010, 0x14014, 0x14016, 0x14018, 0x1401a)),
    (yBoundsShift, (0x15810, 0x15816)),
    (queryShift, (0x17016,)),
    (queryShift // 2, (0xb808,)),
    (worldBoundsShift, (0x17418, 0x1741c, 0x17420, 0x17424, 0x17428, 0x1742c,
                        0x17430, 0x17434, 0x17438, 0x1743c)),
):
    physicsLiterals.update((offset, offset + delta) for offset in oldOffsets)

# Restrict literal edits to Box2D methods that touch the enlarged arrays.
physicsRanges = ((0x3de418, 0x3df5bc), (0x3e6bec, 0x3e70c8),
                 (0x3ed2cc, 0x3ee3a0), (0x3eea40, 0x3eec98))
physicsSites = {}
for first, last in zip(order, order[1:]):
    if tags[first] != '$t' or not any(lo <= first < hi for lo, hi in physicsRanges):
        continue
    for address in range(first, last, 2):
        instruction = half(address)
        if instruction & 0xf800 == 0x4800:  # Thumb LDR from a literal pool
            literal = ((address + 4) & ~3) + 4 * (instruction & 255)
            if word(literal) in physicsLiterals:
                physicsSites[literal] = word(literal)
assert set(physicsSites.values()) == physicsLiterals.keys()
for literal, previous in physicsSites.items():
    put(literal, physicsLiterals[previous])

# Double the inlined initialization lengths and per-axis sweep bound stride.
for address, instruction in {
    0x3de684:0x0189, 0x3e6bf6:0x0189, 0x3e6c5a:0x0189,
    0x3de946:0x02db, 0x3dea44:0x02d2, 0x3debd0:0x02db, 0x3deccc:0x02d2,
    0x3ded34:0x02d2, 0x3df0dc:0x02db, 0x3df148:0x02db, 0x3df210:0x02db,
    0x3df47c:0x02db,
}.items():
    assert half(address) == instruction
    pack_into('<H', img, address, instruction + (1 << 6))

count=0
for first,last in zip(order,order[1:]):
    tag=tags[first]
    if tag=='$d': continue
    if tag=='$a':
        offsets[(first-start)//2]=len(code)
        if first==0x3ef2e8:
            imm(T,traps['__aeabi_f2uiz']);jmp(leave)
        else:
            assert last-first==16 and word(first)==0xe59fc008 and word(first+4)==0xe08fc00c and word(first+12)==0xe12fff1c
            ins=word(first+8)
            assert ins>>12==0xe2400
            val=ins&255;rot=2*(ins>>8&15)
            adj=((val>>rot)|(val<<(32-rot)))&0xffffffff
            addr(0,0,None,-adj)
            target=(first+12+word(first+16))&0xffffffff
            imm(T,target);write(12,T) # the ARM veneer branches via ip
            branch(target&~1)
        continue
    pc=first
    while pc<last:
        x=half(pc)
        offsets[(pc-start)//2]=len(code)
        thumb(x,last)
        # gameswf::glyph_texture_cache::add_glyph_region. The cache slot has
        # been assigned and FT_Load_Char has left both the bitmap and outline
        # in r6. Observe only successful insertions, before the copy/filter.
        if pc==0x39e2d2:
            assert x==0x6d34
            imm(T,0x30038);jmp(leave)
        elif pc in (0x3c94a0,0x3917f0):
            # texture_cache reset and destruction, before releasing the face.
            assert x==(0xb5f0 if pc==0x3c94a0 else 0xb5f8)
            imm(T,0x3003c if pc==0x3c94a0 else 0x30040);jmp(leave)
        elif pc in hudDrawEnd:
            assert x in (0x1c04,0x1c05) and half(pc+2) in (0x07d8,0x07d9)
            # Leave the layout editor and the controls' game state intact.
            mem(T,R[0],0x69,True,1);markzero(T);branch(pc+2,5)
            if pc==0x3121d4:
                # CHudManager constructs these VirtualButtons in every layout.
                # Type 2 includes the composite tilt-layout exit frame (0xab).
                # Other HUD elements and the shop prompt (type 3) stay visible.
                mem(T,R[0],0,True);alu(T,0x49c0b8,7);branch(pc+2,5)
                mem(T,R[0],0x78,True)
                for button in (0,2,4,5):  # attack, enter/exit, accelerator, brake
                    alu(T,button,7);branch(hudDrawEnd[pc],4)
            else:
                branch(hudDrawEnd[pc])
        elif pc==0x2ea57c:
            # _SetTarget(null) on death/despawn can reinitialize an already
            # active FollowCamera. Keep its orbit and still clear the marker.
            assert x==0x4643 and half(pc+2)==0x2b00
            addr(R[4],MEM,disp=aimedPlayer,op=0x3b)
            branch(0x2ea526,4)
        # beginScene2D submits queued transparent geometry (e.g. palm crowns).
        # Keep scene depth bound until it returns, before iterating the HUD.
        elif pc==sceneEndSite:
            assert half(pc-4)==0x4798 and x==0x6974  # blx r3, then ldr r4,[r6,#0x14]
            imm(T,0x30000);jmp(leave)
        # CCustomSceneManager::drawAll. r0 is the active camera before
        # registration. The shared epilogue is reached before returning.
        elif pc==0x2beeb2:
            assert x==0x5960
            imm(T,0x30004);jmp(leave)
        elif pc==0x2bf14a:
            assert x==0xb00b
            imm(T,0x30008);jmp(leave)
        # SpawnPoint::CreateAllSpawnInstances has finished its per-model
        # plan (r1 points to 256 counts), before allocating any objects.
        elif pc==0x2eee14:
            assert x==0x50ca
            imm(T,0x3000c);jmp(leave)
        # SpawnPoint::getSpawnObject, first matching idle instance.
        # Keep the original success and no-instance paths for 1x.
        elif pc==0x2eef24:
            assert x==0x4642 and half(0x2eef20)==0x2400
            imm(T,0x30014);jmp(leave)
        # CameraManager::update, after following the subject and before
        # applying orbit input. r4 = manager, r6 = this frame's seconds.
        elif pc==0x31e33a:
            assert x==0x4bd1
            imm(T,0x30010);jmp(leave)
        # Keep the free-list sentinels from becoming indices at capacity.
        elif pc==0x3deb72:  # b2BroadPhase::CreateProxy
            assert x==0x46a8
            alu(R[5],proxyCapacity,7);branch(pc+2,2)
            imm(T,0x30044);jmp(leave)
        elif pc==0x3e6da4:  # b2PairManager::AddPair, new entry only
            assert x==0x468a
            alu(R[2],pairCapacity,7);branch(pc+2,2)
            imm(T,0x30048);jmp(leave)
        elif pc==0x3e6ecc:  # AddBufferedPair received no slot
            assert x==0x4c10
            markzero(R[0]);branch(0x3e6f0c,4)
        pc+=4 if x>=0xf000 else 2
        count+=1
    assert pc==last
for loc,target in fixups:
    if not start<=target<end or offsets[(target-start)//2]==leave:
        raise ValueError(('bad branch',hex(loc),hex(target)))
    pack_into('<i',code,loc,offsets[(target-start)//2]-loc-4)
# Leave only relocated data, literals, and read-only tables in the guest image.
for a,b in zip(order,order[1:]):
    if tags[a]!='$d': img[a:b]=bytes(b-a)
img[0x1b2de8:start]=bytes(start-0x1b2de8)
# Only translated instructions and dispatch offsets are linked. Reconstruct
# the original data from the player's APK each time the program starts.
(out/'image.delta').write_bytes(image_delta(so, elf, img))
data = offsets.tobytes()
# AMD64 COFF: no absolute host addresses or relocations are required.
def sym(name,off,section,kind=0):
    return pack('<8sIhHBB',name,off,section,kind,2,0)
def section(name,size,off,flags):
    return pack('<8sIIIIIIHHI',name,0,0,size,off,0,0,0,0,flags)
header=pack('<HHIIIHH',0x8664,2,0,100+len(code)+len(data),3,0,0)
header+=section(b'.text',len(code),100,0x60500020)+section(b'.rdata',len(data),100+len(code),0x40500040)
syms=sym(b'armRun',0,1,32)+sym(b'armTrap',leave,1)+sym(b'armMap',0,2)
(out/'game.obj').write_bytes(header+code+data+syms+i32(4))
print(f'{count:,} Thumb instructions, {sum(x=="$a" for x in tags.values())} ARM routines, {len(fixups):,} branches, {len(code):,} x64 text bytes')
