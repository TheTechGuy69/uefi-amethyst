#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "keymap.h"
static struct keymap k; static uint8_t held[256]; static int taps[256], opened;
static void run(uint8_t b,int c,uint32_t a,uint32_t e){ for(uint32_t t=a;t<e;t+=10){ km_step(&k,b,c,t); int p; unsigned char x; while(km_get(&k,&p,&x)){ assert(held[x]!=p); held[x]=p; if(p) taps[x]++; } } }
static void z(void){ memset(&k,0,sizeof k); memset(held,0,256); memset(taps,0,sizeof taps); }
int main(void){
 z(); run(B_UP,CTX_PLAY,0,500); assert(held[KEY_LEFTARROW]&&!held[KEY_UPARROW]); run(B_UP|B_DOWN,CTX_PLAY,500,2500); assert(held[KEY_UPARROW]&&held[KEY_RSHIFT]&&!held[KEY_LEFTARROW]&&!held[KEY_RIGHTARROW]&&taps[KEY_USE]==4);
 run(B_ALL,CTX_PLAY,2500,6400); assert(held[KEY_FIRE]&&held[KEY_UPARROW]&&!taps[KEY_ESCAPE]); run(B_ALL,CTX_PLAY,6400,6600); assert(taps[KEY_ESCAPE]==1&&!held[KEY_FIRE]&&!held[KEY_UPARROW]&&!held[KEY_USE]);
 run(B_ALL,CTX_MENU,6600,12000); assert(taps[KEY_ESCAPE]==1&&!taps[KEY_ENTER]); run(0,CTX_MENU,12000,12100); run(B_POWER,CTX_MENU,12100,13000); assert(taps[KEY_ENTER]==1); run(B_POWER,CTX_PLAY,13000,13500); assert(!held[KEY_FIRE]); run(0,CTX_PLAY,13500,13600); run(B_POWER,CTX_PLAY,13600,13700); assert(held[KEY_FIRE]); run(0,CTX_PLAY,13700,13800); assert(!held[KEY_FIRE]);
 z(); run(B_POWER,CTX_QUESTION,0,500); assert(taps['y']==1&&!taps[KEY_ENTER]);
 z(); run(B_DOWN,CTX_MENU,0,300); run(0,CTX_MENU,300,400); run(B_DOWN,CTX_MENU,400,500); assert(taps[KEY_DOWNARROW]==2);
 z(); run(B_POWER,CTX_DEAD,0,100); assert(held[KEY_USE]&&!held[KEY_FIRE]); run(B_POWER,CTX_TITLE,100,200); assert(!held[KEY_USE]&&!taps[KEY_ESCAPE]); run(0,CTX_TITLE,200,300); run(B_POWER,CTX_TITLE,300,400); assert(taps[KEY_ESCAPE]==1);
 z(); for(uint32_t t=0,r=1;t<4000000;t+=10){ r=r*1103515245u+12345u; run((r>>16)&7,(r>>20)%6,t,t+10); (void)opened; } run(0,CTX_PLAY,4000000,4000100); for(int i=0;i<256;i++) assert(!held[i]);
 puts("keymap ok"); }
