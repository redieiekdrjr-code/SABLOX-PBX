#include <stdint.h>
#include <stddef.h>

#define MB2_BOOT_MAGIC 0x36D76289u
#define BG 0x101827u
#define PANEL 0x18263Au
#define PANEL2 0x263B55u
#define ACCENT 0x39A7FFu
#define WHITE 0xF2F6FCu
#define MUTED 0xA9B8CCu
#define GREEN 0x54D69Au
#define YELLOW 0xF4C96Bu
#define RED 0xF07878u

static volatile uint32_t *fb;
static uint32_t fw, fh, pitch;
static uint32_t screen = 0;
static int mouse_x = 500, mouse_y = 350;
static uint8_t mouse_packet[3], mouse_cycle;
static int mouse_ready;
static uint32_t cursor_bg[16*20];
static int cursor_valid, cursor_old_x, cursor_old_y;
static char typed[96];
static unsigned typed_len;
static unsigned install_step;

static inline uint8_t inb(uint16_t p) { uint8_t v; __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p)); return v; }
static inline void outb(uint16_t p,uint8_t v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static void wait_in(void){ for(int i=0;i<100000;i++) if(inb(0x64)&1) return; }
static void wait_out(void){ for(int i=0;i<100000;i++) if(!(inb(0x64)&2)) return; }
static void mouse_write(uint8_t v){ wait_out(); outb(0x64,0xD4); wait_out(); outb(0x60,v); wait_in(); (void)inb(0x60); }
static void mouse_init(void){
    wait_out(); outb(0x64,0xA8);
    wait_out(); outb(0x64,0x20); wait_in(); uint8_t s=inb(0x60); s|=2; s&=~0x20;
    wait_out(); outb(0x64,0x60); wait_out(); outb(0x60,s);
    mouse_write(0xF6); mouse_write(0xF4); mouse_ready=1;
}
static uint32_t rgb(uint8_t r,uint8_t g,uint8_t b){return ((uint32_t)r<<16)|((uint32_t)g<<8)|b;}
static void pixel(int x,int y,uint32_t c){
    if(!fb||x<0||y<0||(uint32_t)x>=fw||(uint32_t)y>=fh)return;
    volatile uint32_t *row=(volatile uint32_t*)((uintptr_t)fb+(uintptr_t)y*pitch); row[x]=c;
}
static void rect(int x,int y,int w,int h,uint32_t c){for(int yy=0;yy<h;yy++)for(int xx=0;xx<w;xx++)pixel(x+xx,y+yy,c);}
static const uint8_t font[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
static void ch(int x,int y,char c,uint32_t col,int z){
 if(c>='a'&&c<='z')c-=32; int n=-1;
 if(c>='A'&&c<='Z')n=c-'A'; else if(c>='0'&&c<='9')n=26+c-'0';
 if(n<0)return; for(int a=0;a<7;a++)for(int b=0;b<5;b++)if(font[n][a]&(1u<<(4-b)))rect(x+b*z,y+a*z,z,z,col);
}
static void txt(int x,int y,const char*s,uint32_t c,int z){while(*s){if(*s==' '){x+=4*z;s++;continue;}ch(x,y,*s++,c,z);x+=6*z;}}
static void frame(const char*t){int w=(int)fw-160,h=(int)fh-170,x=80,y=48;rect(x+5,y+7,w,h,0x080D16);rect(x,y,w,h,PANEL);rect(x,y,w,36,PANEL2);txt(x+16,y+13,t,WHITE,2);rect(x+w-30,y+10,18,16,RED);}
static void taskbar(void){
 int y=(int)fh-52;rect(0,y,(int)fw,52,0x0B1220);rect(0,y,(int)fw,2,ACCENT);
 rect(14,y+8,104,36,ACCENT);txt(31,y+20,"START",WHITE,2);
 txt(135,y+20,"SASHA OS 0.3",MUTED,1);
 txt((int)fw-118,y+20,mouse_ready?"MOUSE OK":"READY",GREEN,1);
}
static void desktop(void){
 rect(0,0,(int)fw,(int)fh,BG);
 for(uint32_t y=0;y<fh-52;y++){uint8_t q=(uint8_t)(20+y*22/(fh?fh:1));rect(0,(int)y,(int)fw,1,rgb(10,q,30+q));}
 txt(30,26,"SASHA OS",WHITE,3);txt(32,58,"A NEW DESKTOP EXPERIENCE",MUTED,1);
 const char* names[]={"FILES","SETTINGS","BROWSER","KEYBOARD","CALCULATOR","NOTEPAD"};
 for(int i=0;i<6;i++){int x=24+(i/3)*130,y=115+(i%3)*132;rect(x,y,76,76,PANEL2);rect(x+17,y+17,42,38,(i==1)?YELLOW:ACCENT);rect(x+23,y+24,30,24,PANEL);txt(x-1,y+84,names[i],WHITE,1);}
 taskbar();
}
static void files_app(void){desktop();frame("FILE MANAGER");txt(110,112,"PLACES",MUTED,1);txt(110,150,"HOME",WHITE,2);txt(110,185,"SYSTEM",WHITE,2);txt(110,220,"MEDIA",WHITE,2);txt(300,120,"DOCUMENTS",YELLOW,2);txt(300,175,"DOWNLOADS",YELLOW,2);txt(300,230,"PICTURES",YELLOW,2);txt(300,310,"DEMO: REAL DISK STORAGE IS NOT READY",MUTED,1);}
static void settings_app(void){desktop();frame("CONTROL PANEL");txt(115,115,"SYSTEM AND PERSONALIZATION",ACCENT,2);txt(115,160,"SASHA OS 0.3 PREVIEW",WHITE,2);txt(115,200,"KERNEL: INDEPENDENT C KERNEL",WHITE,1);txt(115,235,"PLATFORM: X86 32-BIT",WHITE,1);txt(115,285,"INPUT DEVICES",ACCENT,2);txt(115,325,mouse_ready?"PS/2 MOUSE: ENABLED":"PS/2 MOUSE: NOT DETECTED",WHITE,1);txt(115,360,"KEYBOARD: PS/2",WHITE,1);}
static void browser_app(void){desktop();frame("SASHA WEB");rect(100,94,(int)fw-200,36,0x0D1726);txt(112,108,"ADDRESS: INTERNET SUPPORT IS IN DEVELOPMENT",WHITE,1);txt(125,175,"SASHA WEB BROWSER",ACCENT,3);txt(125,225,"NETWORK DRIVER: NOT INSTALLED",YELLOW,2);txt(125,265,"THIS BUILD CANNOT OPEN WEBSITES YET.",WHITE,1);txt(125,300,"WI-FI / ETHERNET AND TCP/IP ARE NEXT STEPS.",MUTED,1);}
static void keyboard_app(void){
 desktop();frame("ON-SCREEN KEYBOARD");rect(110,105,(int)fw-220,48,0x0D1726);txt(125,123,typed_len?typed:"CLICK KEYS BELOW",WHITE,2);
 const char* rows[]={"1234567890","QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
 int yy=185;
 for(int r=0;r<4;r++){int len=0;while(rows[r][len])len++;int bw=48,g=6,total=len*(bw+g);int xx=((int)fw-total)/2;for(int k=0;k<len;k++){rect(xx+k*(bw+g),yy,bw,42,PANEL2);char one[2]={rows[r][k],0};txt(xx+k*(bw+g)+17,yy+15,one,WHITE,2);}yy+=52;}
 rect((int)fw/2-100,yy,200,42,ACCENT);txt((int)fw/2-53,yy+15,"SPACE",WHITE,1);
 txt(115,yy+60,"BACKSPACE: CLICK THE RED KEY AT RIGHT",MUTED,1);rect((int)fw-155,yy-5,45,42,RED);txt((int)fw-143,yy+9,"DEL",WHITE,1);
}
static void calculator_app(void){desktop();frame("CALCULATOR");txt(130,125,"BASIC CALCULATOR",ACCENT,2);txt(130,180,"CALCULATOR UI PREVIEW",WHITE,2);txt(130,230,"NUMBER PAD AND OPERATIONS WILL BE ADDED",MUTED,1);}
static void notepad_app(void){desktop();frame("NOTEPAD");txt(115,110,"SIMPLE TEXT EDITOR",ACCENT,2);rect(105,145,(int)fw-210,(int)fh-260,0x0D1726);txt(125,165,typed_len?typed:"TEXT INPUT PREVIEW",WHITE,2);txt(115,(int)fh-90,"SAVING TO DISK IS NOT IMPLEMENTED YET",MUTED,1);}
static void start_menu(void){
 desktop();int y=(int)fh-52-390;rect(14,y,330,380,PANEL);rect(14,y,330,3,ACCENT);txt(38,y+22,"SASHA OS",WHITE,2);
 txt(38,y+62,"1 FILE MANAGER",WHITE,2);txt(38,y+100,"2 CONTROL PANEL",WHITE,2);txt(38,y+138,"3 WEB BROWSER",WHITE,2);txt(38,y+176,"4 ON-SCREEN KEYBOARD",WHITE,1);txt(38,y+214,"5 CALCULATOR",WHITE,2);txt(38,y+252,"6 NOTEPAD",WHITE,2);txt(38,y+290,"8 INSTALL SASHA OS",GREEN,1);
}
static void installer_app(void){
 desktop();frame("SASHA OS SETUP - PREVIEW");
 txt(112,105,"SASHA OS INSTALLATION WIZARD",ACCENT,2);
 if(install_step==0){
  txt(112,155,"WELCOME TO SASHA OS SETUP",WHITE,2);
  txt(112,205,"THIS WIZARD SHOWS THE PLANNED INSTALLATION FLOW.",MUTED,1);
  txt(112,235,"DISK WRITING IS NOT IMPLEMENTED IN THIS BUILD.",YELLOW,1);
  txt(112,285,"PRESS NEXT TO REVIEW THE INSTALLATION OPTIONS.",WHITE,1);
 }else if(install_step==1){
  txt(112,155,"CHOOSE INSTALLATION TARGET",WHITE,2);
  rect(112,195,(int)fw-240,58,PANEL2);txt(130,216,"VIRTUAL DISK - 20 GB (DEMO ONLY)",WHITE,2);
  txt(112,280,"NO REAL DISK IS DETECTED OR MODIFIED.",YELLOW,1);
  txt(112,310,"PARTITIONING AND FORMATTING ARE NOT AVAILABLE.",MUTED,1);
 }else if(install_step==2){
  txt(112,155,"READY TO INSTALL - PREVIEW",WHITE,2);
  txt(112,205,"THE REAL INSTALLER NEEDS A DISK DRIVER",MUTED,1);
  txt(112,235,"AND A FILE SYSTEM BEFORE IT CAN WRITE DATA.",MUTED,1);
  txt(112,290,"CONTINUE TO VIEW THE FINISH SCREEN.",WHITE,1);
 }else{
  txt(112,155,"SETUP PREVIEW COMPLETE",GREEN,2);
  txt(112,205,"NO FILES WERE WRITTEN TO ANY DRIVE.",YELLOW,1);
  txt(112,245,"SASHA OS IS STILL RUNNING FROM THE ISO.",WHITE,1);
  txt(112,290,"THANK YOU FOR TESTING THE INSTALLER DESIGN.",MUTED,1);
 }
 rect(112,(int)fh-145,120,42,PANEL2);txt(151,(int)fh-130,"BACK",WHITE,1);
 rect((int)fw-252,(int)fh-145,140,42,ACCENT);txt((int)fw-213,(int)fh-130,install_step==3?"FINISH":"NEXT",WHITE,1);
 txt(112,(int)fh-88,"INSTALLER PROTOTYPE - DOES NOT INSTALL OR FORMAT A DISK",YELLOW,1);
}
static void draw(void){cursor_valid=0;switch(screen){case 1:files_app();break;case 2:settings_app();break;case 3:start_menu();break;case 4:browser_app();break;case 5:keyboard_app();break;case 6:calculator_app();break;case 7:notepad_app();break;case 8:installer_app();break;default:desktop();}}
static void cursor(void){
 int x=mouse_x,y=mouse_y;
 if(cursor_valid){for(int yy=0;yy<20;yy++)for(int xx=0;xx<16;xx++){int px=cursor_old_x+xx,py=cursor_old_y+yy;if(px>=0&&py>=0&&(uint32_t)px<fw&&(uint32_t)py<fh){volatile uint32_t *row=(volatile uint32_t*)((uintptr_t)fb+(uintptr_t)py*pitch);row[px]=cursor_bg[yy*16+xx];}}}
 for(int yy=0;yy<20;yy++)for(int xx=0;xx<16;xx++){int px=x+xx,py=y+yy;cursor_bg[yy*16+xx]=0;if(px>=0&&py>=0&&(uint32_t)px<fw&&(uint32_t)py<fh){volatile uint32_t *row=(volatile uint32_t*)((uintptr_t)fb+(uintptr_t)py*pitch);cursor_bg[yy*16+xx]=row[px];}}
 cursor_old_x=x;cursor_old_y=y;cursor_valid=1;
 for(int i=0;i<15;i++){pixel(x+i/2,y+i,WHITE);pixel(x+i/2+1,y+i,0x101827);}
 for(int i=0;i<8;i++)pixel(x+4+i,y+12+i,WHITE);
}
static void open_app(uint32_t n){screen=n;draw();cursor();}
static void click_at(int x,int y){
 int bar=(int)fh-52;
 if(y>=bar&&x<125){screen=3;draw();cursor();return;}
 if(screen==3){int top=(int)fh-52-390;if(y>=top+52&&y<top+92)open_app(1);else if(y<top+130&&y>=top+92)open_app(2);else if(y<top+168&&y>=top+130)open_app(4);else if(y<top+206&&y>=top+168)open_app(5);else if(y<top+244&&y>=top+206)open_app(6);else if(y<top+284&&y>=top+244)open_app(7);else if(y>=top+280&&y<top+330){install_step=0;open_app(8);}return;}
 if(screen==0){if(x<115&&y>=115&&y<235)open_app(1);else if(x<115&&y>=245&&y<365)open_app(2);else if(x>=145&&x<255&&y>=115&&y<235)open_app(4);else if(x>=145&&x<255&&y>=245&&y<365)open_app(5);else if(x<115&&y>=379&&y<500)open_app(6);else if(x>=145&&x<255&&y>=379&&y<500)open_app(7);return;}
 if(x>(int)fw-125&&y<100){open_app(0);return;}
 if(screen==8){int by=(int)fh-145;if(y>=by&&y<by+42){if(x<250){if(install_step)install_step--;else open_app(0);}else if(x>(int)fw-260){if(install_step<3)install_step++;else open_app(0);}draw();cursor();return;}}
 if(screen==5){
  int yy=185;const char* rows[]={"1234567890","QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
  for(int r=0;r<4;r++){int len=0;while(rows[r][len])len++;int bw=48,g=6,total=len*(bw+g),xx=((int)fw-total)/2;if(y>=yy&&y<yy+42&&x>=xx&&x<xx+total){int k=(x-xx)/(bw+g);if(k<len&&typed_len<94)typed[typed_len++]=rows[r][k];draw();cursor();return;}yy+=52;}
  if(y>=yy&&y<yy+42&&typed_len<94)typed[typed_len++]=' ';
  else if(x>(int)fw-165&&y>=yy-5&&y<yy+37&&typed_len)typed[--typed_len]=0;
  draw();cursor();
 }
}
static void mouse_poll(void){
 if(!mouse_ready)return;
 while((inb(0x64)&0x21)==0x21){uint8_t v=inb(0x60);if(mouse_cycle==0){if(!(v&8))continue;mouse_packet[0]=v;mouse_cycle=1;}else if(mouse_cycle==1){mouse_packet[1]=v;mouse_cycle=2;}else{mouse_packet[2]=v;mouse_cycle=0;
 int dx=(int)(int8_t)mouse_packet[1],dy=(int)(int8_t)mouse_packet[2];mouse_x+=dx;mouse_y-=dy;
 if(mouse_x<0)mouse_x=0;if(mouse_y<0)mouse_y=0;if(mouse_x>=(int)fw)mouse_x=(int)fw-1;if(mouse_y>=(int)fh)mouse_y=(int)fh-1;
 cursor();if(mouse_packet[0]&1)click_at(mouse_x,mouse_y);
 }}
}
static void keyboard_poll(void){
 if(!(inb(0x64)&1)||(inb(0x64)&0x20))return;uint8_t k=inb(0x60);if(k&0x80)return;
 uint32_t n=screen;if(k==0x02)n=0;else if(k==0x03)n=1;else if(k==0x04)n=2;else if(k==0x32)n=3;else if(k==0x05)n=4;else if(k==0x06)n=5;else if(k==0x07)n=6;else if(k==0x09){install_step=0;n=8;}else if(k==0x01)n=0;
 if(n!=screen)open_app(n);
}
static int init_fb(uint32_t magic,uint32_t*info){
 if(magic!=MB2_BOOT_MAGIC||!info)return 0;uint8_t*p=(uint8_t*)info+8,*end=(uint8_t*)info+info[0];
 while(p+8<=end){uint32_t t=*(uint32_t*)p,s=*(uint32_t*)(p+4);if(s<8||p+s>end)break;
 if(t==8&&s>=32){uint64_t a=*(uint64_t*)(p+8);pitch=*(uint32_t*)(p+16);fw=*(uint32_t*)(p+20);fh=*(uint32_t*)(p+24);if(p[28]==32&&p[29]==1&&fw>=640&&fh>=480){fb=(volatile uint32_t*)(uintptr_t)a;return 1;}}
 if(t==0)break;p+=(s+7u)&~7u;}return 0;
}
void kernel_main(uint32_t magic,uint32_t*info){
 if(!init_fb(magic,info)){volatile uint16_t*v=(volatile uint16_t*)0xB8000;const char*m="SASHA OS 0.3: FRAMEBUFFER NOT AVAILABLE";for(int i=0;m[i]&&i<80;i++)v[i]=(uint16_t)(0x1F00u|(uint8_t)m[i]);for(;;)__asm__ volatile("hlt");}
 mouse_init();draw();cursor();for(;;){keyboard_poll();mouse_poll();__asm__ volatile("pause");}
}
