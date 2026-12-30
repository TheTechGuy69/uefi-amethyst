import subprocess,sys,time,os,socket,json,re,shutil
efi,secs,shots,pre=sys.argv[1],float(sys.argv[2]),[float(x) for x in sys.argv[3].split(',')],sys.argv[4];mem=os.environ.get('MEM','2048')
d='esp';os.makedirs(d+'/EFI/BOOT',exist_ok=True);shutil.copy(efi,d+'/EFI/BOOT/BOOTAA64.EFI');shutil.copy(os.environ.get('PAY','payload.bin'),d+'/lin.bin');s='/tmp/q2.sock'
if os.path.exists(s):os.unlink(s)
p=subprocess.Popen(['qemu-system-aarch64','-M','virt,gic-version=3,acpi=off','-cpu','max','-smp','8','-m',mem,'-bios','/usr/share/qemu-efi-aarch64/QEMU_EFI.fd','-device','ramfb','-drive','file=fat:rw:'+d+',format=raw,if=none,id=h','-device','virtio-blk-pci,drive=h','-display','none','-serial','file:'+pre+'.log','-monitor','none','-qmp','unix:'+s+',server,nowait','-net','none','-no-reboot'])
time.sleep(1.5);c=socket.socket(socket.AF_UNIX);c.connect(s);f=c.makefile('rw');f.readline()
def q(x,**a):
    f.write(json.dumps({'execute':x,'arguments':a})+'\n');f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r:return r
q('qmp_capabilities');t0=time.time();from PIL import Image;im=[]
while 'lin1: buttons' not in open(pre+'.log',errors='replace').read(): time.sleep(.3)
t0=time.time()
for t in shots:
  try:
    time.sleep(max(0,t0+t-time.time()));n=os.path.abspath(f'{pre}-{t:g}.raw');a=int(re.search(r'framebuffer at (0x[0-9a-f]+)',open(pre+'.log',errors='replace').read()).group(1),16);q('pmemsave',val=a,size=1220*2712*4,filename=n);im.append(Image.frombytes('RGB',(1220,2712),open(n,'rb').read(),'raw','BGRX').resize((610,1356)));os.unlink(n)
  except OSError as e:print('stopped before',t);im=im[-2:];break
time.sleep(max(0,t0+secs-time.time()));p.kill();o=Image.new('RGB',(sum(i.width+10 for i in im),1356));y=0
for i in im:o.paste(i,(y,0));y+=i.width+10
o.save(pre+'.png')
