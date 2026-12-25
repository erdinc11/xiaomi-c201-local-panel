#define DEF '7'
struct pollfd{int fd;short ev,re;};
extern int hal_motor_init(void),hal_motor_speed_set(int),hal_motor_dir_set(int),hal_motor_step_set(int),hal_motor_run(void),hal_motor_stop(void),tmi8160_ircut_set_mode(int);
extern int Tmi8160_Spi_Write_register(int,int);
extern int read(int,void*,unsigned),write(int,const void*,unsigned),poll(struct pollfd*,unsigned long,int);
extern void _exit(int);
int log_err(void){return 0;}
int log_debug(void){return 0;}
static char norm(char c){
 if(c>='0'&&c<='7')return c;
 if(c>='a'&&c<='h')return c;
 return DEF;
}
static void setspeed(char c){
 if(c<='7'){hal_motor_speed_set(c-'0');return;}
 hal_motor_speed_set(6);
 int v=160-(c-'a')*20;
 Tmi8160_Spi_Write_register(0x26,v);Tmi8160_Spi_Write_register(0x27,0);
 Tmi8160_Spi_Write_register(0x46,v);Tmi8160_Spi_Write_register(0x47,0);
}
void _start(void){
 char c,sp;int running=0,idle=0,dir=-1;char spd=0;
 struct pollfd p={0,1,0};
 if(hal_motor_init()!=0)_exit(1);
 write(3,"Y",1);
 for(;;){
  int r=poll(&p,1,10);
  if(r>0){
   if(read(0,&c,1)!=1)_exit(0);
   if(c>='0'&&c<='3'){
    if(read(0,&sp,1)!=1)_exit(0);
    char s=norm(sp);int d=c-'0';
    if(!running||d!=dir||s!=spd){
     if(running)hal_motor_stop();
     setspeed(s);spd=s;
     hal_motor_dir_set(d);hal_motor_step_set(1<<20);hal_motor_run();
     running=1;dir=d;
    }
    idle=0;write(3,"Y",1);
   }else if(c=='S'){
    if(running){hal_motor_stop();running=0;}
    write(3,"Y",1);
   }else if(c=='D'||c=='N'){
    if(running){hal_motor_stop();running=0;}
    int e=tmi8160_ircut_set_mode(c=='N');
    write(3,e?"E":"Y",1);
   }
  }else if(r==0&&running&&++idle>=50){
   hal_motor_stop();running=0;
  }
 }
}
