"""Fit locale text to the original 3.1.2 SWF and the PC settings fields."""
from functools import lru_cache
import re
from struct import unpack_from
import zlib

# StringManager sheet order (mtf has no strings in this edition).
SHEETS = 'ch6y menu mtf global ch2 init ch3 ch4 ch5 ch6m ch7 about'.split()


def rect(buf, start):
    bits = buf[start] >> 3
    size = (5+bits*4+7)//8
    packed = int.from_bytes(buf[start:start+size], 'big')
    result = []
    for i in range(4):
        value = (packed >> (8*size-5-(i+1)*bits)) & ((1 << bits)-1)
        result.append(value - (1 << bits) if value >> (bits-1) else value)
    return result, start+size


@lru_cache
def fields(data):
    raw = (data/'newmenu_mahesh123.swf').read_bytes()
    assert raw[:3] == b'CWS'
    stream = zlib.decompress(raw[8:])
    i = rect(stream, 0)[1] + 4
    result = {}
    while i < len(stream):
        tag, = unpack_from('<H', stream, i)
        size = tag & 63
        i += 2
        if size == 63:
            size, = unpack_from('<I', stream, i)
            i += 4
        end = i+size
        if tag>>6 == 37:  # DefineEditText
            ident, = unpack_from('<H', stream, i)
            (left,right,top,bottom), pos = rect(stream, i+2)
            flags, extra = stream[pos:pos+2]
            if flags & 1:
                pos += 4  # flags and font id
                if extra & 128:
                    pos = stream.index(0, pos)+1
                em, = unpack_from('<H', stream, pos)
                pos += 2 + 4*bool(flags&4) + 2*bool(flags&2)
                if extra & 32:
                    left_margin, right_margin = unpack_from('<HH', stream, pos+1)
                    left += left_margin + right_margin
                result[ident] = (right-left)/em, (bottom-top)/em
        i = end
    return result


def targets(sheet, i, key):
    # Pair each class of text with the relevant SWF field, or a tighter
    # representative field where the game reuses a label across screens.
    # Limit manual lines and leave space for gutters and glyph rounding.
    if sheet=='pc-settings':
        if i in ('general','display','graphics','advanced'):
            return 210,1
        if i in ('performance','balanced','qualityMode','on','off','original'):
            return 351,1
        return 350,1
    if sheet=='selector':
        return 351,1
    if sheet.startswith('ch'):
        if any(k in key for k in ('INTRO','ENDING','MIDDLE','RETRY')):
            return 245, 3
        if '_TITLE' in key or '_STARTS_HERE' in key or key=='CH5_FLASHBACK':
            return 238, 1
        if '_TIMER' in key:
            return 230, 1
        if '_GOAL' in key or '_OBJECTIVE' in key:
            return 429, 1
        if '_NEWS' in key:
            return None  # news isn't a fixed cutscene field
    if sheet=='init':
        return [239,234,232,234][i],1
    if sheet=='global':
        if i<=32:
            return 401,1
        if 33<=i<=45 and i!=43:
            return 512,1
        if i in (99,103):
            return 245, 3
        if 47<=i<=61:
            return 249, 1
        if 63<=i<=77:
            return 395, 2
        if 78<=i<=107 and i!=102:
            return 236,1
        if i in (43,102):
            return 512, 2
        if 110<=i<=144 and i%2==0:
            return 477, 6
        if 108<=i<=145:
            return 480, 1
        if 215<=i<=245:
            return 319, 2
        if 151<=i<=208:
            return 337, 1
        if 146<=i<=150:
            return 241,2
        if 209<=i<=214:
            return 505,2
        if 247<=i<=261:
            return 429, 1
        if i in (262,263,264):
            return 235,1
    if sheet=='menu':
        if i in (11,32,33,34,35,37,38):
            return 512, 2
        if i in (101,104,105,106,109,110,111,114,117,118,121,124,127):
            return 493, 10
        if i in (132,133):
            return 30, 2
        if i==77:
            return 425, 4
        if i==87:
            return 429, 1
        if 85<=i<=94:
            return 438, 1
        if i==61:
            return 388, 1
        if 2<=i<=8 or i==17 or i==129:
            return None  # unchanged language self-names, brand and number sample
        if i==42:
            return 244,1  # txtCutsceneSkipButton has its own right-aligned field
        if i in (40,41,43,44,45,46):
            return 48,1
        if i in (55,56,57,83):
            return 467,1
        if i in (1,12,22,26,27,28,29,30):
            return 347,1
        return 210,1
    if sheet=='about':
        return 252,1
    return None



def visible(line):
    return re.sub(r'\\[01n]', '', line)


def wrap_words(line, width, measure):
    """Minimize the line count, then prefer balanced phrases at natural breaks."""
    if measure(line) <= width:
        return line
    words = line.split(' ')
    # One back pointer per word. Preserve the markup and all original spaces.
    cost = [(float('inf'), 0., 0)] * len(words) + [(0, 0., 0)]
    for start in reversed(range(len(words))):
        used = 0.
        for j in range(start, len(words)):
            used += measure(words[j]) + (measure(' ') if j > start else 0.)
            if used > width:
                break
            count, penalty, _ = cost[j+1]
            if j+1 < len(words):
                last = visible(words[j])
                first = visible(words[j+1])
                if first.startswith((',', '.', '!', '?', ':', ';', '»', ')')):
                    continue
                if last.lower() in ('в','у','к','с','и','а','от','о','на','по','за','из','не','для',
                                    'со','об','без','под','над','но','—','bir','ve','ya','bu'):
                    penalty += 25
                if last.endswith(('.', '!', '?', '…')) and last not in ('L.C.', 'Dr.', 'Mr.'):
                    penalty -= width**2 * 0.09
                elif last.endswith((',', ':', ';')):
                    penalty -= width**2 * 0.03
            cost[start] = min(cost[start], (count + 1, penalty + (width - used)**2, j+1))
    if cost[0][0] == float('inf'):
        return line  # let the caller report the exact field and excess
    rows = []
    start = 0
    while start < len(words):
        end = cost[start][2]
        rows.append(' '.join(words[start:end]))
        start = end
    return '\n'.join(rows)


def verify_layout(data, font, texts, pc_labels=None, selector=(), reflow=False):
    boxes=fields(data)
    keys={int(value,16):key for key,value in re.findall(
        r'\s+(\w+)\s*=\s*(0x[0-9a-fA-F]+)\s+#groupid',
        (data/'Common_text.pycst').read_text('utf-8'))}
    cmap=font.getBestCmap()
    em=font['head'].unitsPerEm
    @lru_cache(None)
    def measure(line):
        return sum(font['hmtx'][cmap[ord(c)]][0] for c in visible(line))/em

    count=0
    issues=[]
    for sheet,strings in {**texts, 'pc-settings': pc_labels or {}, 'selector': selector}.items():
        for i,line in (strings.items() if isinstance(strings,dict) else enumerate(strings)):
            key=keys.get((SHEETS.index(sheet)<<12)+i,'') if sheet in SHEETS else ''
            bounds=targets(sheet,i,key)
            if re.search(r'\n[，。？！：；、）》」』”]|[（《「『“]\n|(?:阿|小)\s*\n\s*[PTJ]', visible(line)):
                issues.append(f'{sheet}:{i} awkward line break {line!r}')
            if not bounds or not visible(line).strip():
                continue
            box,limit=bounds
            width,height=boxes[box]
            if reflow and limit>1:
                # Respect translator-supplied breaks first. Only rebalance
                # paragraphs when they would overflow the available rows.
                wrapped='\n'.join(wrap_words(row,width-.35,measure) for row in line.split('\n'))
                if wrapped.count('\n')>=limit and r'\n' not in line:
                    wrapped=wrap_words(line.replace('\n',' '),width-.35,measure)
                strings[i]=line=wrapped
            rows=line.split('\n')
            longest=max(map(measure,rows))
            if longest > width-.35 or len(rows)>min(limit,height):
                issues.append(f'{sheet}:{i} field {box} {longest:.2f} x {len(rows)} '
                              f'limit {width-.35:.2f} x {limit} {line!r}')
            count+=1
    if issues:
        raise ValueError('\n'.join(issues))
    print(f'{count} nonblank rows checked against SWF width budgets, including dialogue and tutorials.')
