import subprocess,sys,time,os,socket,json,re
# qemu.py EFI SECONDS "t:key,t:key" "t,t(shots)" PREFIX
efi,secs,keys,shots,pre=sys.argv[1],float(sys.argv[2]),sys.argv[3],sys.argv[4],sys.argv[5]
d='build/esp';os.makedirs(d+'/EFI/BOOT',exist_ok=True)
import shutil;shutil.copy(efi,d+'/EFI/BOOT/BOOTAA64.EFI')
if not os.path.exists(d+'/doom.wad'):shutil.copy('../wad/usr/share/games/doom/freedoom1.wad',d+'/doom.wad')
s='/tmp/qmp.sock'
if os.path.exists(s):os.unlink(s)
log=open(pre+'.log','wb')
p=subprocess.Popen(['qemu-system-aarch64','-M','virt','-cpu','max,pauth=off','-accel','tcg,thread=multi','-smp','2','-m',os.environ.get('MEM','2048'),'-bios','/usr/share/qemu-efi-aarch64/QEMU_EFI.fd','-device','ramfb','-device','qemu-xhci','-device','usb-kbd','-drive','file=fat:rw:'+d+',format=raw,if=none,id=h','-device','virtio-blk-pci,drive=h','-display','none','-serial','stdio','-monitor','none','-qmp','unix:'+s+',server,nowait','-net','none','-no-reboot'],stdout=log,stderr=subprocess.STDOUT)
for _ in range(50):
    try:c=socket.socket(socket.AF_UNIX);c.connect(s);break
    except OSError:time.sleep(.1)
f=c.makefile('rw');f.readline()
def q(x,**a):
    f.write(json.dumps({'execute':x,'arguments':a})+'\n');f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r:return r
q('qmp_capabilities')
t0=None;pics=[]
while t0 is None:
    time.sleep(.2)
    if b'DOOM_START' in open(pre+'.log','rb').read():t0=time.time()
    if p.poll() is not None:break
ev=[(float(a.split(':')[0]),'k',a.split(':')[1]) for a in keys.split(',') if a]+[(float(a),'s','') for a in shots.split(',') if a]
for t,k,v in sorted(ev):
    time.sleep(max(0,t0+t-time.time()))
    if p.poll() is not None:break
    if k=='k':q('send-key',keys=[{'type':'qcode','data':x} for x in v.split('+')])
    else:
        a=int(re.search(rb'TEST_FB 0*([0-9A-Fa-fx]+)',open(pre+'.log','rb').read()).group(1).replace(b'0x',b''),16);fn=os.path.abspath(f'{pre}-{t:g}.raw')
        q('pmemsave',val=a,size=1224*2712*4,filename=fn)
        from PIL import Image
        i=Image.frombuffer('RGBX',(1224,2712),open(fn,'rb').read(),'raw','BGRX',0,1).convert('RGB').crop((0,0,1220,2712));i.rotate(90,expand=True).resize((904,407)).save(fn[:-3]+'png');os.unlink(fn);pics.append(fn[:-3]+'png')
try:p.wait(max(0,t0+secs-time.time()))
except subprocess.TimeoutExpired:p.kill()
print(re.sub(rb'\x1b\[[0-9;=?]*[a-zA-Z]',b'',open(pre+'.log','rb').read()).decode('latin1')[-2600:])

if pics:
    from PIL import Image
    im=Image.new('RGB',(904,407*len(pics)));[im.paste(Image.open(x),(0,407*n)) for n,x in enumerate(pics)];im.save(pre+'.png')
