import struct,sys
k,d=(open(x,'rb').read() for x in sys.argv[1:3]);b=struct.pack('<4I',0x314e494c,1,len(k),len(d)).ljust(512,b'\0')+k;b+=bytes(-len(b)%4096)+d;b+=bytes(-len(b)%512);open(sys.argv[3],'wb').write(b);print(len(b))
