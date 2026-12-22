"""Summarize evidence from the original local binaries and a --trace run."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
import csv,hashlib,io,json,sys,zipfile
from game_inputs import DATA, apk_path
root=Path('build')
tag=sys.argv[1]
apk=apk_path()
out=dict(apk=apk.name,apk_sha256=hashlib.sha256(apk.read_bytes()).hexdigest(),
         data_files=len([p for p in DATA.iterdir() if p.is_file()]))
with zipfile.ZipFile(apk) as z:
    dex=z.read('classes.dex')
    out['dex_strings']={s:s.encode() in dex for s in [
        'GLSurfaceView','setRenderer','setEGLConfigChooser','eglChooseConfig',
        'setEGLContextClientVersion','setAntiAlias','setEGLContextFactory']}
    for name in ('libsanangeles.so','libStormGLOFT.so'):
        data=z.read('lib/armeabi/'+name)
        elf=ELFFile(io.BytesIO(data))
        syms=list(elf.get_section_by_name('.dynsym').iter_symbols())
        out[name]=dict(sha256=hashlib.sha256(data).hexdigest(),
            needed=[t.needed for t in elf.get_section_by_name('.dynamic').iter_tags('DT_NEEDED')],
            graphics_imports=sorted(s.name for s in syms if s.name.startswith(('gl','egl')) and not s['st_value']),
            extensions={e:e.encode() in data for e in [
                'GL_EXT_texture_filter_anisotropic','GL_ARB_multisample','GL_OES_draw_texture']})
rows=list(csv.DictReader((root/f'{tag}-gl.csv').open()))
def calls(op,key=None):
    return sum(int(r['count']) for r in rows if r['operation']==op and (key is None or int(r['arg0'],16)==key))
out['trace']=dict(name=tag,draws=calls('glDrawElements')+calls('glDrawArrays'),calls={
    k:calls(k) for k in ('glReadPixels','glCopyTexImage2D','glCompressedTexImage2D','glTexImage2D','glTexSubImage2D','glStencilOp','glBufferData')},
    anisotropy_sets=calls('glTexParameteri',0x84fe),
    anisotropy_limit_queries=calls('glGetIntegerv',0x84ff)+calls('glGetFloatv',0x84ff),
    enabled_draws={n:calls('drawEnabled',k) for n,k in dict(fog=0xb60,blending=0xbe2,depth=0xb71,
        lighting=0xb50,cull=0xb44,alphaTest=0xbc0,stencil=0xb90,multisampleExplicit=0x809d,
        lineSmooth=0xb20,pointSmooth=0xb10).items()},
    sampling=[r for r in rows if r['operation'] in ['drawMinMag','drawWrapST','drawTextureMode','drawFogRange','drawViewport']])
(root/f'{tag}-audit.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps(out['trace'],indent=2))
