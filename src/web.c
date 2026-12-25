#define _GNU_SOURCE
#include "mi.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/reboot.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define DATA "/mnt/data/c201."
static unsigned char buf[768*1024],latest[sizeof buf],out[sizeof buf];
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static unsigned size,frames;
static long long updated;
extern atomic_int iq_applied,iq_failed;
static atomic_int mode,night=-1,mic,motor,ao,lamp;
static int h=360,tx=-1,rx=-1;
static char ptzspeed='7';
static int spdok(char c){return (c>='0'&&c<='7')||(c>='a'&&c<='h');}
static long long ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000LL+t.tv_nsec/1000000;}
static int exists(const char *p){return !access(p,F_OK);}
static int number(const char *p,int d){
 FILE *f=fopen(p,"r");if(!f)return d;
 int v;if(fscanf(f,"%d",&v)!=1)v=d;fclose(f);return v;
}
static int save(const char *p,int v){
 char tmp[128];snprintf(tmp,sizeof tmp,"%s.new",p);
 int f=open(tmp,O_WRONLY|O_CREAT|O_TRUNC,0600);if(f<0)return -1;
 int ok=dprintf(f,"%d\n",v)>0&&!fsync(f);close(f);
 return ok?rename(tmp,p):-1;
}
static int resolution(int v){return v==360||v==540||v==720||v==1080;}
static void gpio_prep(int n){
 char p[64];snprintf(p,sizeof p,"/sys/class/gpio/gpio%d/value",n);
 if(access(p,F_OK)){
  int f=open("/sys/class/gpio/export",O_WRONLY);
  if(f>=0){char b[16];int l=snprintf(b,sizeof b,"%d",n);write(f,b,l);close(f);usleep(50000);}
 }
 snprintf(p,sizeof p,"/sys/class/gpio/gpio%d/direction",n);
 int f=open(p,O_WRONLY);if(f>=0){write(f,"out",3);close(f);}
}
static int gpio_wr(int n,int v){
 gpio_prep(n);char p[64];snprintf(p,sizeof p,"/sys/class/gpio/gpio%d/value",n);
 int f=open(p,O_WRONLY);if(f<0)return-1;
 int ok=write(f,v?"1":"0",1)==1;close(f);return ok?0:-1;
}
static int gpio_rd(int n){
 char p[64];snprintf(p,sizeof p,"/sys/class/gpio/gpio%d/value",n);
 int f=open(p,O_RDONLY);if(f<0)return-1;
 char c=0;int ok=read(f,&c,1)==1;close(f);return ok?(c=='1'?1:0):-1;
}
static void lampio(int v){gpio_wr(60,v);atomic_store(&lamp,v);}
static void lampset(int v){lampio(v);save(DATA"lamp",v);}
static int btn_idle=-1,btn_count;
static void key_init(void){
 char p[64];snprintf(p,sizeof p,"/sys/class/gpio/gpio44/value");
 if(access(p,F_OK)){
  int f=open("/sys/class/gpio/export",O_WRONLY);
  if(f>=0){write(f,"44",2);close(f);usleep(50000);}
 }
 snprintf(p,sizeof p,"/sys/class/gpio/gpio44/direction");
 int f=open(p,O_WRONLY);if(f>=0){write(f,"in",2);close(f);}
}
static void button_check(void){
 static int last=-1,stable=0;static long long edge=0,lastPress=0;
 long long t=ms();
 int v=gpio_rd(44);if(v<0)return;
 if(btn_idle<0)btn_idle=v;
 int raw=(v!=btn_idle);
 if(raw!=last){last=raw;edge=t;return;}
 if(t-edge<25)return;
 if(raw&&!stable){
  stable=1;
  if(t-lastPress>2000)btn_count=0;
  lastPress=t;
  if(++btn_count>=15){
   btn_count=0;
   unlink(DATA"net");unlink("/tmp/trial");unlink("/tmp/sta.conf");
   int f=open(DATA"reset",O_WRONLY|O_CREAT|O_TRUNC,0600);
   if(f>=0){write(f,"1\n",2);fsync(f);close(f);}
   sync();usleep(200000);reboot(RB_AUTOBOOT);
  }
 }else if(!raw&&stable)stable=0;
}
static int ack(void){
 struct pollfd p={rx,POLLIN,0};char ch;
 return poll(&p,1,1000)>0&&read(rx,&ch,1)==1&&ch=='Y';
}
static pthread_mutex_t hardware=PTHREAD_MUTEX_INITIALIZER,outlock=PTHREAD_MUTEX_INITIALIZER;
static int sendcmd(const char *s,int n){
 if(!motor)return 0;
 pthread_mutex_lock(&hardware);
 int ok=write(tx,s,n)==n&&ack();
 pthread_mutex_unlock(&hardware);return ok;
}
static int move(char ch){return sendcmd(&ch,1);}
static void motor_start(void){
 int a[2],b[2];if(pipe(a)||pipe(b))return;
 if(!fork()){
  close(a[1]);close(b[0]);dup2(a[0],0);dup2(b[1],3);
  if(b[1]>3)close(b[1]);
  execl("/bin/motor","motor",NULL);_exit(1);
 }
 close(a[0]);close(b[1]);tx=a[1];rx=b[0];motor=ack();
 fprintf(stderr,"C201 motor %d\n",(int)motor);
}
static void illumination(void){
 static long long check,change,warm;static int count,primed,initial,original;
 long long t=ms();if(t<check)return;check=t+500;
 int m=mode,target=m==1;
 if(m==2){
  target=night==1;
  double y;uint32_t shutter,gain;
  if(!mi_ae_info(&y,&shutter,&gain)){
   double ev=shutter*(gain/1024.);
   int cross=target?(ev<18000&&y>85):(ev>400000||y<48);
   count=cross?count+1:0;
   if(count>=8&&t>=change){target=!target;count=0;}
  }
 }else count=0;
 /* Perform one full day/night cycle after the output has stabilised.
  * Leave the saved preference alone; skip if already switched by the user. */
 if(!warm){warm=t;initial=m;}
 if(initial!=m)primed=2;
 if(!primed && t-warm>=16000 && frames>=50){primed=1;warm=t;initial=m;original=target;}
 if(primed==1){
  if(t-warm<2000)target=!original;
  else {primed=2;count=0;target=original;}
 }
 if(night==target)return;
 /* The C201 filter actuator takes 1 for daylight and 0 for infrared. */
 int first=night<0,lampv=atomic_load(&lamp);
 if(motor&&!move(target?'D':'N'))return;
 mi_night(target);night=target;change=t+20000;
 if(first?lampv<0:lampv!=target)lampset(target);
}
static int16_t ring[16384];static unsigned samples;
static void capture(void){
 int16_t pcm[4096];uint64_t pts;
 int n=mi_audio_read(pcm,4096,&pts);
 if(n<=0||n>4096)return;
 pthread_mutex_lock(&lock);
 for(int i=0;i<n;i++)ring[samples++%16384]=pcm[i];
 pthread_mutex_unlock(&lock);
}
static unsigned char aud[36000];
static short pbuf[80000];
static int audok=-1,plen,pos;
static unsigned int audoff(int i){
 int o=4+i*4;
 return aud[o]|(aud[o+1]<<8)|(aud[o+2]<<16)|((unsigned)aud[o+3]<<24);
}
static int loadaud(void){
 if(audok>=0)return audok;
 audok=0;
 int f=open("/etc/ip.ulaw",O_RDONLY);if(f<0)return 0;
 int n=read(f,aud,sizeof aud);close(f);
 if(n<60||memcmp(aud,"C2AU",4))return 0;
 audok=1;return 1;
}
static int clipadd(int ci){
 if(!loadaud())return 0;
 unsigned int a=audoff(ci),b=audoff(ci+1);
 if(a<56||b<a||b>(unsigned)sizeof aud)return 0;
 static const short st[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
 static const signed char it[16]={-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8};
 int pred=0,idx=0;
 for(unsigned int p=a;p<b;p++){
  int byte=aud[p];
  for(int k=0;k<2;k++){
   int code=k?(byte>>4):(byte&15);
   int step=st[idx],diff=step>>3;
   if(code&4)diff+=step;
   if(code&2)diff+=step>>1;
   if(code&1)diff+=step>>2;
   pred=(code&8)?pred-diff:pred+diff;
   if(pred>32767)pred=32767;else if(pred<-32768)pred=-32768;
   idx+=it[code];if(idx<0)idx=0;else if(idx>88)idx=88;
   if(plen<80000)pbuf[plen++]=pred;
  }
 }
 return 1;
}
static void gapadd(int ms){int n=ms*8;while(n-->0&&plen<80000)pbuf[plen++]=0;}
static void build_setup(void){plen=0;clipadd(0);gapadd(60);}
static void build_addr(void){plen=0;clipadd(1);gapadd(60);}
static void build_ip(const char *ip){
 plen=0;clipadd(2);gapadd(50);
 for(const char *p=ip;*p;p++){
  if(*p=='.'){gapadd(170);continue;}
  if(*p>='0'&&*p<='9'){clipadd(3+*p-'0');gapadd(45);}
 }
 gapadd(60);
}
static int wlanip(char *out){
 int s=socket(AF_INET,SOCK_DGRAM,0);if(s<0)return 0;
 struct ifreq ifr;memset(&ifr,0,sizeof ifr);strcpy(ifr.ifr_name,"wlan0");
 int ok=ioctl(s,SIOCGIFADDR,&ifr)==0;close(s);
 if(!ok)return 0;
 struct sockaddr_in *a=(struct sockaddr_in*)&ifr.ifr_addr;
 if(!a->sin_addr.s_addr)return 0;
 strcpy(out,inet_ntoa(a->sin_addr));return 1;
}
static void voice(void){
 static long long check,next,due;
 static int mode,active,playing,ipcnt,ipdone;
 static char ip[40];
 long long t=ms();
 if(t>=check){
  check=t+250;
  int setup=exists("/tmp/setup");
  int muted=exists("/tmp/mute");
  int smode=0;
  if(setup&&!muted)smode=exists("/tmp/client")?2:1;
  int na=!setup&&exists("/tmp/online")&&!muted;
  if(smode){
   if(mode!=smode){mode=smode;active=1;playing=0;next=0;}
  }else if(na){
   char cur[40];
   if(wlanip(cur)){
    if(mode!=3||strcmp(cur,ip)){
     strcpy(ip,cur);mode=3;active=1;playing=0;next=0;ipcnt=0;ipdone=0;
    }
   }else{mode=0;active=0;playing=0;}
  }else{mode=0;active=0;playing=0;}
  if(!active){
   if(ao){mi_ao_stop();ao=0;}
   return;
  }
 }
 if(!active)return;
 if(t>=next){
  if(mode==1){
   next=t+15000;build_setup();
   if(!ao)ao=mi_ao_start()==0;if(!ao)return;
   pos=0;playing=1;due=t;
  }else if(mode==2){
   next=t+15000;build_addr();
   if(!ao)ao=mi_ao_start()==0;if(!ao)return;
   pos=0;playing=1;due=t;
  }else if(mode==3&&ipcnt<3){
   ipcnt++;next=t+15000;build_ip(ip);
   if(!ao)ao=mi_ao_start()==0;if(!ao)return;
   pos=0;playing=1;due=t;
  }else if(mode==3){
   if(!ipdone){ipdone=1;playing=0;if(ao){mi_ao_stop();ao=0;}}
   return;
  }
 }
 if(playing&&t>=due){
  short pcm[640];
  for(int i=0;i<320;i++){
   int s=pos<plen?pbuf[pos++]:0;
   s/=2;
   pcm[i*2]=pcm[i*2+1]=s;
  }
  mi_ao_write(pcm,640);due+=40;
  if(pos>=plen)playing=0;
 }
 if(ao)mi_ao_pump();
}
static void sendall(int fd,const void *data,size_t len){
 const char *p=data;
 while(len){ssize_t n=write(fd,p,len);if(n<=0)return;p+=n;len-=n;}
}
static void reply(int fd,int status,const char *type,const void *s,size_t n){
 dprintf(fd,"HTTP/1.0 %d %s\r\nContent-Type: %s\r\nCache-Control: no-store\r\nX-Frame-Options: DENY\r\nX-Content-Type-Options: nosniff\r\nCross-Origin-Resource-Policy: same-origin\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",status,status==200?"OK":"Error",type,n);
 sendall(fd,s,n);
}
static void result(int fd,int ok){reply(fd,ok?200:400,"text/plain",ok?"OK":"NO",2);}
static void file(int fd,const char *p,const char *type){
 FILE *f=fopen(p,"rb");if(!f){result(fd,0);return;}
 pthread_mutex_lock(&outlock);
 size_t n=fread(out,1,65536,f);fclose(f);reply(fd,200,type,out,n);
 pthread_mutex_unlock(&outlock);
}
static int join(char *body){
 char *pw=strchr(body,'\n');if(!pw)return 0;*pw++=0;
 size_t n=strlen(body),k=strlen(pw);
 if(n<1||n>32||(k&&k<8)||k>63||strpbrk(pw,"\n\r")||strchr(body,'\r'))return 0;
 FILE *f=fopen("/tmp/candidate","w");if(!f)return 0;
 fprintf(f,"ctrl_interface=/var/run/wpa_supplicant\nnetwork={\n ssid=");
 for(size_t i=0;i<n;i++)fprintf(f,"%02x",(unsigned char)body[i]);
 if(k)fprintf(f,"\n psk=\"%s\"",pw);else fprintf(f,"\n key_mgmt=NONE");
 fprintf(f,"\n scan_ssid=1\n}\n");
 return !fclose(f)&&!rename("/tmp/candidate","/tmp/trial");
}
static void request(int fd){
 char b[4096]={0},url[100],method[8];size_t len=0;
 while(len<sizeof(b)-1&&!strstr(b,"\r\n\r\n")){
  ssize_t n=read(fd,b+len,sizeof(b)-1-len);if(n<=0)return;len+=n;
 }
 char *end=strstr(b,"\r\n\r\n");if(!end||sscanf(b,"%7s %99s",method,url)!=2)return;
 char *body=end+4;end[2]=0;
 int setup=exists("/tmp/setup");
 if(!strcmp(method,"POST")){
  if(!strcasestr(b,"\r\nX-C201: 1\r\n")){result(fd,0);return;}
  char *p=strcasestr(b,"\r\nContent-Length:");
  unsigned n=p?strtoul(p+17,NULL,10):0;
  if(n>160||body-b+n>=sizeof b){result(fd,0);return;}
  while(len<(size_t)(body-b)+n){
   ssize_t r=read(fd,b+len,body-b+n-len);if(r<=0)return;len+=r;
  }
  body[n]=0;
  if(strlen(body)!=n){result(fd,0);return;}
  if(setup){
   if(!strcmp(url,"/join"))result(fd,join(body));
   else if(!strcmp(url,"/mute"))result(fd,*body=='1'?!save("/tmp/mute",1):!unlink("/tmp/mute"));
   else result(fd,0);
   return;
  }
  if(!strcmp(url,"/ptz")&&n>=1&&n<=2){
   if(n==1&&*body=='S'){result(fd,sendcmd("S",1));return;}
   if(*body>='0'&&*body<='3'&&(n==1||spdok(body[1]))){
    char c[2]={*body,n==2?body[1]:ptzspeed};
    result(fd,sendcmd(c,2));return;
   }
  }
  if(!strcmp(url,"/speed")&&n==1&&spdok(*body)){
   if(!save(DATA"ptzspeed",*body)){ptzspeed=*body;result(fd,1);}else result(fd,0);return;
  }
  if(!strcmp(url,"/mode")&&n==1&&*body>='0'&&*body<='2'){
   int v=*body-'0';
   if(v==mode||!save(DATA"mode",v)){
    mode=v;
    if(v==0)lampset(0);else if(v==1)lampset(1);else lampset(night==1);
    result(fd,1);
   }else result(fd,0);
   return;
  }
  if(!strcmp(url,"/lamp")&&n==1&&(*body=='0'||*body=='1')){lampset(*body-'0');result(fd,1);return;}
  if(!strcmp(url,"/res")&&resolution(atoi(body))){
   int v=atoi(body);
   if(v==h){result(fd,1);return;}
   if(save(DATA"try",v)){result(fd,0);return;}
   result(fd,1);shutdown(fd,SHUT_WR);usleep(500000);sync();reboot(RB_AUTOBOOT);return;
  }
  result(fd,0);return;
 }
 if(strcmp(method,"GET")){result(fd,0);return;}
 if(!strcmp(url,"/state")){
  char s[300];pthread_mutex_lock(&lock);
  int n=snprintf(s,sizeof s,"{\"setup\":%d,\"bad\":%d,\"mute\":%d,\"h\":%d,\"mode\":%d,\"night\":%d,\"lamp\":%d,\"mic\":%d,\"motor\":%d,\"samples\":%u,\"frames\":%u,\"ao\":%d,\"iq\":%d,\"iqFail\":%d,\"g60\":%d,\"g80\":%d,\"g81\":%d,\"btn\":%d,\"bn\":%d}",setup,exists("/tmp/badwifi"),exists("/tmp/mute"),h,(int)mode,(int)night,(int)atomic_load(&lamp),(int)mic,(int)motor,samples,frames,(int)ao,(int)iq_applied,(int)iq_failed,gpio_rd(60),gpio_rd(80),gpio_rd(81),gpio_rd(44),btn_count);
  pthread_mutex_unlock(&lock);reply(fd,200,"application/json",s,n);return;
 }
 if(!strcmp(url,"/")||setup){
  if(setup&&!strcmp(url,"/networks"))file(fd,"/tmp/networks","text/plain;charset=utf-8");
  else file(fd,"/etc/panel.html","text/html;charset=utf-8");return;
 }
 if(!strncmp(url,"/audio?",7)){
  unsigned start=strtoul(url+7,NULL,10);
  pthread_mutex_lock(&outlock);
  pthread_mutex_lock(&lock);
  unsigned last=samples,n=last-start;
  if(n>8192||!start)n=last<2400?last:2400;
  memcpy(out,&last,4);
  for(unsigned i=0;i<n;i++)memcpy(out+4+2*i,&ring[(last-n+i)%16384],2);
  pthread_mutex_unlock(&lock);
  reply(fd,200,"application/octet-stream",out,4+2*n);
  pthread_mutex_unlock(&outlock);return;
 }
 if(!strncmp(url,"/frame.jpg",10)){
  pthread_mutex_lock(&outlock);
  pthread_mutex_lock(&lock);size_t n=ms()-updated<3000?size:0;
  memcpy(out,latest,n);pthread_mutex_unlock(&lock);
  reply(fd,n?200:503,"image/jpeg",out,n);
  pthread_mutex_unlock(&outlock);return;
 }
 result(fd,0);
}
static void *conn(void *arg){
 int fd=(int)(long)arg;request(fd);close(fd);return NULL;
}
static void *http(void *arg){
 int s=*(int*)arg,one=1;
 for(;;){
  int fd=accept(s,NULL,NULL);if(fd<0){if(errno!=EINTR)sleep(1);continue;}
  struct timeval t={1,0};
  setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);
  setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
  setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
  pthread_attr_t a;pthread_t th;pthread_attr_init(&a);pthread_attr_setstacksize(&a,65536);
  if(pthread_create(&th,&a,conn,(void*)(long)fd))close(fd);else pthread_detach(th);
  pthread_attr_destroy(&a);
 }
 return NULL;
}
int main(void){
 signal(SIGPIPE,SIG_IGN);umask(077);
 int trial=number(DATA"try",0);
 h=number(DATA"height",360);if(!resolution(h))h=360;
 if(resolution(trial)){h=trial;unlink(DATA"try");sync();}
 mode=number(DATA"mode",2);
 gpio_wr(80,1);gpio_wr(81,0);key_init();
 {int l=number(DATA"lamp",-1);if(l!=0&&l!=1)l=(mode==1);lampio(l);}
 {int s=number(DATA"ptzspeed",'7');if(spdok((char)s))ptzspeed=(char)s;}
 motor_start();
 int s=socket(AF_INET,SOCK_STREAM,0),one=1;
 setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
 struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(80)};
 if(bind(s,(void*)&a,sizeof a)||listen(s,12))return 3;
 pthread_t thread;if(pthread_create(&thread,NULL,http,&s))return 4;
 struct mi_cfg cfg={.w=320,.h=180,.fps=15,.kbps=240,.codec=MI_H264,.sub_w=h*16/9,.sub_h=h,.sub_fps=10,.snapshot=1,.snapshot_q=87,.auto3a=1,.ae_target=94,.antiflicker=1,.mains_hz=50};
 long long start=ms();
 int ok=!mi_start(&cfg)&&mi_venc_fd(2)>=0;
 if(ok)mic=mi_audio_start(-1)==0;
 fprintf(stderr,"C201 %dp sensor=%d mic=%d\n",h,ok,(int)mic);
 int fds[5]={-1,-1,-1,-1,-1};
 if(ok){mi_fds(&fds[0],&fds[3]);fds[2]=mi_venc_fd(2);if(mic)fds[4]=mi_audio_fd();}
 for(;;){
  if(!frames&&ms()-start>13000&&(trial||h!=360)){
   if(!trial)save(DATA"height",360);
   sync();reboot(RB_AUTOBOOT);return 7;
  }
  fd_set set;FD_ZERO(&set);int max=-1;
  for(int i=0;i<5;i++)if(fds[i]>=0){FD_SET(fds[i],&set);if(fds[i]>max)max=fds[i];}
  struct timeval tv={0,30000};
  if(select(max+1,&set,NULL,NULL,&tv)<0){if(errno==EINTR)continue;return 8;}
  if(fds[3]>=0&&FD_ISSET(fds[3],&set))mi_fe_ready();
  if(mic&&(fds[4]<0||FD_ISSET(fds[4],&set)))capture();
  voice();
  if(ok)illumination();
  button_check();
  for(int i=0;i<3;i++)if(fds[i]>=0&&FD_ISSET(fds[i],&set)){
   uint64_t pts;int n=mi_read_stream(i,buf,sizeof buf,&pts);
   if(i==2&&n>4&&buf[0]==255&&buf[1]==216){
    pthread_mutex_lock(&lock);memcpy(latest,buf,n);size=n;updated=ms();frames++;pthread_mutex_unlock(&lock);
    if(frames==5&&trial){save(DATA"height",h);trial=0;}
   }
  }
 }
}
