// Classic ESP32 handheld, Arduino ESP32 3.x
#include <WiFi.h>
#include <WiFiUdp.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <TJpg_Decoder.h>
#include <atomic>

#include "RoverSecrets.h"
constexpr int CS_PIN=14, DC_PIN=26, RESET_PIN=25, SCK_PIN=18, MOSI_PIN=23;
constexpr int XPIN=34, YPIN=35;
Adafruit_ILI9341 tft(CS_PIN,DC_PIN,RESET_PIN);
WiFiClient tcp;
HTTPClient http;
WiFiUDP udp;
IPAddress rover(192,168,4,1);
uint8_t jpeg[24576];
uint16_t tile[32*32];
std::atomic<uint32_t> lastFrame{0}, lastAck{0};
std::atomic<bool> centered{false};
int cx=0,cy=0;
uint32_t fps=0;

// A single atomic snapshot keeps the two axes from the same sample.
std::atomic<uint32_t> stickXY{(100u<<8)|100u};
constexpr int HUD_X=260, HUD_Y=180, SIDE=56;
uint16_t underlay[SIDE*SIDE]={};
GFXcanvas16 hud(SIDE,SIDE);

void rememberBackground(int x,int y,int w,int h,const uint16_t* src){
  int left=max(x,HUD_X), top=max(y,HUD_Y);
  int right=min(x+w,HUD_X+SIDE), bottom=min(y+h,HUD_Y+SIDE);
  if(right<=left || bottom<=top) return;
  for(int r=top;r<bottom;r++){
    memcpy(underlay+(r-HUD_Y)*SIDE+left-HUD_X,
           src+(r-y)*w+left-x,(right-left)*sizeof(uint16_t));
  }
}

void drawStick(bool ready){
  uint16_t* buf=hud.getBuffer();
  if(!buf) return;
  memcpy(buf,underlay,sizeof(underlay));
  uint32_t sample=stickXY.load();
  int x=int((sample>>8)&255)-100, y=int(sample&255)-100;
  // Fade only this corner so the camera remains visible through the HUD.
  for(int i=0;i<SIDE*SIDE;i++) buf[i]=(buf[i]&0xF7DEu)>>1;
  hud.drawRoundRect(0,0,SIDE,SIDE,6,ILI9341_WHITE);
  hud.drawFastHLine(5,28,46,0xAD55);
  hud.drawFastVLine(28,5,46,0xAD55);
  int dx=28+x*21/100, dy=28-y*21/100;
  hud.fillCircle(dx,dy,5,ILI9341_BLACK);
  hud.fillCircle(dx,dy,4,ready?ILI9341_CYAN:ILI9341_YELLOW);
  tft.drawRGBBitmap(HUD_X,HUD_Y,buf,SIDE,SIDE);
}

bool drawTile(int16_t x,int16_t y,uint16_t w,uint16_t h,uint16_t* pixels){
  if(x<0 || y<0 || w>16 || h>16 || x+w>160 || y+h>120) return false;
  for(int row=0;row<h;row++){
    for(int col=0;col<w;col++){
      int i=4*row*w+2*col;
      tile[i]=tile[i+1]=tile[i+2*w]=tile[i+2*w+1]=pixels[row*w+col];
    }
  }
  rememberBackground(2*x,2*y,2*w,2*h,tile);
  tft.drawRGBBitmap(2*x,2*y,tile,2*w,2*h);
  return true;
}
int axis(int pin,int center){
  int d=center-analogRead(pin);
  int a=abs(d);
  if(a<=150) return 0;
  int span=d>0?center:4095-center;
  return (d>0?1:-1)*constrain((a-150)*100/(span-150),0,100);
}
bool fresh(uint32_t stamp,uint32_t limit){
  return stamp!=0 && (uint32_t)(millis()-stamp)<limit;
}
void controls(void*){
  bool bound=false;
  uint8_t seq=0;
  for(;;){
    int x=axis(XPIN,cx), y=-axis(YPIN,cy); // Forward positive
    stickXY.store((uint32_t(x+100)<<8)|uint32_t(y+100));
    if(WiFi.status()!=WL_CONNECTED){
      if(bound) udp.stop();
      bound=false; lastAck=0; centered=false; lastFrame=0;
    }else{
      if(!bound) bound=udp.begin(4211);
      if(bound){
        uint8_t p[]={0x52,1,++seq,(uint8_t)x,(uint8_t)y,(uint8_t)fresh(lastFrame.load(),600)};
        bool sent=udp.beginPacket(rover,4210) && udp.write(p,sizeof(p))==sizeof(p) && udp.endPacket();
        static uint32_t report=0;
        if(millis()-report>=200){
          report=millis();
          Serial.printf("HAND X %d Y %d sent %d video %d\n",x,y,sent,p[5]);
        }
        for(int i=0;i<6;i++){
          int n=udp.parsePacket();
          if(n<=0) break;
          uint8_t a[3];
          bool fromRover=udp.remoteIP()==rover && udp.remotePort()==4210;
          int count=udp.read(a,3);
          if(fromRover && n==3 && count==3 && a[0]==0x41 && uint8_t(seq-a[1])<8){
            centered=a[2]!=0; lastAck=millis();
          }
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}
void showStatus(){
  bool link=fresh(lastAck.load(),300);
  bool video=fresh(lastFrame.load(),600);
  const char* state=!link?"NO LINK":!video?"NO VIDEO":!centered.load()?"CENTER":"LINK OK";
  char label[28];
  snprintf(label,sizeof(label),"%-8s %2lu FPS Y%+4d",state,(unsigned long)fps,int(stickXY.load()&255)-100);
  tft.setCursor(2,2);
  tft.setTextColor(link && video && centered.load()?ILI9341_GREEN:ILI9341_YELLOW,ILI9341_BLACK);
  tft.print(label);
  drawStick(link && video && centered.load());
}
void setup(){
  Serial.begin(115200);
  SPI.begin(SCK_PIN,-1,MOSI_PIN,CS_PIN);
  tft.begin(40000000); tft.setRotation(1); tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(2); tft.setTextWrap(false);
  tft.println("HANDHELD"); tft.println("Release joystick");
  delay(1500);
  for(int i=0;i<64;i++){cx+=analogRead(XPIN);cy+=analogRead(YPIN);delay(4);}
  cx/=64; cy/=64;
  if(cx<1200 || cx>2900 || cy<1200 || cy>2900){
    tft.println("Check stick and reset");
    while(true) delay(1000);
  }
  TJpgDec.setJpgScale(1); TJpgDec.setSwapBytes(false); TJpgDec.setCallback(drawTile);
  tft.fillScreen(ILI9341_BLACK);
  Serial.println("HANDHELD DRIVE v2 joining rover");
  WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(SSID,PASS);
  if(xTaskCreatePinnedToCore(controls,"stick",5120,nullptr,2,nullptr,1)!=pdPASS){
    tft.println("Control task failed"); while(true) delay(1000);
  }
}
bool getFrame(){
  static bool opened=false;
  if(!opened){
    opened=http.begin(tcp,"http://192.168.4.1/jpg");
    if(!opened) return false;
    http.setReuse(true); http.setConnectTimeout(400); http.setTimeout(500);
  }
  int status=http.GET();
  int n=http.getSize();
  if(status==200 && n>0 && n<=(int)sizeof(jpeg)){
    auto* stream=http.getStreamPtr();
    if(stream && stream->readBytes(jpeg,n)==(size_t)n){
      return TJpgDec.drawJpg(0,0,jpeg,n)==JDR_OK;
    }
  }
  http.end(); tcp.stop(); opened=false;
  return false;
}
void loop(){
  static uint32_t start=millis(), frames=0, retry=0;
  bool ok=WiFi.status()==WL_CONNECTED && getFrame();
  if(ok){lastFrame=millis(); frames++;}
  else{
    if(WiFi.status()!=WL_CONNECTED && millis()-retry>6000){
      retry=millis(); WiFi.reconnect();
    }
    delay(80);
  }
  uint32_t elapsed=millis()-start;
  if(elapsed>=1000){
    fps=(frames*1000UL+elapsed/2)/elapsed; frames=0; start=millis();
    Serial.printf("HANDHELD %lu FPS, control ACK %d\n",(unsigned long)fps,fresh(lastAck.load(),300));
  }
  showStatus();
  delay(1);
}
