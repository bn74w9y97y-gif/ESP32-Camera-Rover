// Classic ESP32-U, Arduino ESP32 3.x. Keep wheels lifted for first tests.
#include <WiFi.h>
#include <WiFiUdp.h>
#include "esp_camera.h"
#include "esp_http_server.h"

// Driver A = left wheel, B = right wheel, as viewed from behind.
// Keep the same motor polarity as the working rover. Flip individual flags if needed.
constexpr bool REVERSE_LEFT=false;
constexpr bool REVERSE_RIGHT=false;
constexpr bool REVERSE_TURN=false;
constexpr int A1PIN=16, A2PIN=17, B1PIN=18, B2PIN=19;
int leftPct=0, rightPct=0;
#include "RoverSecrets.h"
WiFiUDP udp;
httpd_handle_t server=nullptr;
bool cameraOK=false;
uint32_t lastControl=0;
bool armed=false, connected=false;

void motor(int a,int b,int value) {
  int duty=abs(value)*255/100; // 8-bit drive, zero at neutral
  if(value>=0){ ledcWrite(b,0); ledcWrite(a,duty); }
  else { ledcWrite(a,0); ledcWrite(b,duty); }
}
void applyControls(int x,int y) {
  // Positive X turns right. Normalize both wheels together to preserve the turn.
  const int turn=REVERSE_TURN ? -x : x;
  const int left=y+turn, right=y-turn;
  int scale=100;
  if(abs(left)>scale) scale=abs(left);
  if(abs(right)>scale) scale=abs(right);
  leftPct=left*100/scale;
  rightPct=right*100/scale;
  motor(A1PIN,A2PIN,REVERSE_LEFT ? -leftPct : leftPct);
  motor(B1PIN,B2PIN,REVERSE_RIGHT ? -rightPct : rightPct);
}
void haltBoot(const char* msg){
  Serial.println(msg);
  while(true) delay(1000);
}
bool cameraStart(){
  camera_config_t c={};
  c.pin_d0=36; c.pin_d1=39; c.pin_d2=34; c.pin_d3=35;
  c.pin_d4=32; c.pin_d5=33; c.pin_d6=25; c.pin_d7=26;
  c.pin_sccb_sda=21; c.pin_sccb_scl=22;
  c.pin_vsync=14; c.pin_href=13; c.pin_pclk=27;
  c.pin_pwdn=-1; c.pin_reset=-1; c.pin_xclk=-1;
  c.xclk_freq_hz=24000000;
  c.ledc_timer=LEDC_TIMER_0; c.ledc_channel=LEDC_CHANNEL_0;
  c.pixel_format=PIXFORMAT_JPEG; c.frame_size=FRAMESIZE_QQVGA;
  c.jpeg_quality=16; c.fb_count=1; c.fb_location=CAMERA_FB_IN_DRAM;
  c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
  esp_err_t e=esp_camera_init(&c);
  Serial.printf("ROVER camera init 0x%x\n",(unsigned)e);
  return e==ESP_OK;
}
esp_err_t photo(httpd_req_t* req){
  camera_fb_t* f=cameraOK ? esp_camera_fb_get() : nullptr;
  if(!f) return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"No frame");
  httpd_resp_set_type(req,"image/jpeg");
  httpd_resp_set_hdr(req,"Cache-Control","no-store");
  esp_err_t result=httpd_resp_send(req,(const char*)f->buf,f->len);
  esp_camera_fb_return(f);
  return result;
}
void setup(){
  Serial.begin(115200);
  delay(700);
  Serial.println("TWO WHEEL ROVER boot");
  {
    const int pins[]={A1PIN,A2PIN,B1PIN,B2PIN};
    for(int p:pins){pinMode(p,OUTPUT);digitalWrite(p,LOW);}
    for(int i=0;i<4;i++) if(!ledcAttachChannel(pins[i],16000,8,i+2)) haltBoot("Motor PWM failed");
  }
  applyControls(0,0);
  if(!WiFi.softAP(SSID,PASS,1,0,1)) haltBoot("AP failed");
  Serial.println(WiFi.softAPIP());
  if(!udp.begin(4210)) haltBoot("UDP failed");
  delay(500);
  cameraOK=cameraStart();
  if(!cameraOK) haltBoot("Camera failed. Drive locked.");
  httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
  cfg.lru_purge_enable=true;
  if(httpd_start(&server,&cfg)!=ESP_OK) haltBoot("HTTP failed");
  httpd_uri_t jpg={};
  jpg.uri="/jpg"; jpg.method=HTTP_GET; jpg.handler=photo;
  if(httpd_register_uri_handler(server,&jpg)!=ESP_OK) haltBoot("Route failed");
  Serial.println("ROVER ready. Center joystick.");
}
void loop(){
  static uint32_t report=0;
  static bool moving=false;
  if(connected && millis()-lastControl>=300){
    applyControls(0,0);
    armed=false; connected=false;
    Serial.println("ROVER link lost - stopped. Center stick.");
  }
  int n=udp.parsePacket();
  if(n>0){
    uint8_t p[6];
    IPAddress to=udp.remoteIP();
    uint16_t port=udp.remotePort();
    int got=udp.read(p,sizeof(p));
    if(n>got) udp.clear();
    if(n==6 && got==6 && p[0]==0x52 && p[1]==1 && p[5]<=1){
      int x=(int8_t)p[3], y=(int8_t)p[4];
      if(abs(x)<=100 && abs(y)<=100){
        lastControl=millis(); connected=true;
        if(!p[5]) armed=false;
        else if(x==0 && y==0) armed=true;
        applyControls(armed?x:0,armed?y:0);
        bool driving=leftPct!=0 || rightPct!=0;
        uint8_t ack[]={0x41,p[2],(uint8_t)armed};
        if(udp.beginPacket(to,port)){udp.write(ack,3);udp.endPacket();}
        if(millis()-report>=200 || driving!=moving){
          report=millis();
          Serial.printf("ROVER X %d Y %d video %d ready %d LEFT %d RIGHT %d\n",
                        x,y,p[5],armed,leftPct,rightPct);
        }
        moving=driving;
      }
    }
  }
  if(!connected && millis()-report>=1000){
    report=millis(); Serial.println("ROVER waiting for joystick packets");
  }
  delay(2);
}
