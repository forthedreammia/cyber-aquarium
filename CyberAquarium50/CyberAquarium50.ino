#include <SPI.h>
#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_ST7789.h>
#include <math.h>

Adafruit_ST7789 tft(&SPI, 7, 5, 10);
constexpr int16_t panelWidth = 240, panelHeight = 320;
// Center the square scene under the cubic prism in either portrait orientation.
constexpr int16_t sceneSize = 240, sceneTop = (panelHeight - sceneSize) / 2;
GFXcanvas16 frame(sceneSize, sceneSize);
Preferences prefs;
unsigned fishMode, plants, meals, frames;
unsigned long lastMeal, lastFrame, reportAt;
bool sensorOK;
bool screenFlipped;
uint8_t sensorId;
float seconds, current, scareUntil;
unsigned scares, bites;
unsigned long tapAt;
bool tapPending;
float gravity[3], level[3], leftAxis[3];
bool tiltReady, calibrating;
unsigned long calibrationAt;
unsigned levelSamples;
const uint16_t aqua = 0x57ff, coral = 0xfb2a, gold = 0xff24, lilac = 0xd4ff;
const uint16_t leaf = 0x576a, moss = 0x2448;

struct Fish {
  int kind;
  float x, y, phase;
  int facing;
  float noticeAt=0, escapeUntil=0, awayX=0, awayY=0;
};
Fish fish[] = {{1,52,63,0,1},{1,86,55,.8,1},{1,70,78,1.6,1},
               {2,157,116,2,-1},{2,202,145,4,-1},{3,65,167,3,1},{4,125,98,5,-1},{5,181,70,6,1},{6,113,120,7,-1}};
struct Pellet {float x, y; bool active; int owner;};
Pellet food[6];

bool readRegs(uint8_t reg, uint8_t *data, size_t count) {
  Wire.beginTransmission(0x53);
  Wire.write(reg);
  if (Wire.endTransmission(false) || Wire.requestFrom((uint8_t)0x53, count) != count) return false;
  while (count--) *data++ = Wire.read();
  return true;
}

bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(0x53);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool setupSensor() {
  if (!readRegs(0, &sensorId, 1) || (sensorId != 0xe5 && sensorId != 0xe6)) return false;
  // ADXL34x single-tap latch. Polling it captures impulses between display frames.
  return writeReg(0x2d, 0) && writeReg(0x2c, 0x0c) && writeReg(0x31, 0x0b)
      && writeReg(0x1d, 32) && writeReg(0x21, 55) && writeReg(0x2a, 7)
      && writeReg(0x2e, 0x40) && writeReg(0x2d, 8);
}

void feed() {
  if (meals && millis() - lastMeal < 1200) return;
  lastMeal = millis();
  meals++;
  int start=random(24,62);
  for (int i=0;i<6;i++) food[i]={float(start+i*26+random(-8,9)),float(random(7,23)),true,-1};
  for (auto &f:fish) f.noticeAt=seconds+random(15,175)*.01f;
}

void scatter() {
  scares++;
  scareUntil=seconds+1.35f;
  int i=0;
  for (auto &f:fish) {
    float angle=6.28318f*i++/(sizeof(fish)/sizeof(fish[0]))+seconds*.13f;
    f.awayX=120+98*cosf(angle);
    f.awayY=115+87*sinf(angle);
    f.escapeUntil=scareUntil+random(0,55)*.01f;
  }
  for (auto &p:food) p.owner=-1;
}

void registerTap(unsigned long now) {
  if (tapPending && now-tapAt<85) return; // Reject enclosure ringing.
  if (tapPending && now-tapAt<=360) {
    tapPending=false;
    scatter();
  } else {
    if (tapPending) feed();
    tapPending=true;
    tapAt=now;
  }
}

void sampleMotion(unsigned long now) {
  static unsigned long last;
  if (!sensorOK || now-last<20) return;
  last=now;
  uint8_t raw[6];
  if (!readRegs(0x32,raw,6)) return;
  float a[3];
  for (int i=0;i<3;i++) a[i]=(int16_t)(raw[2*i]|(raw[2*i+1]<<8))/256.f;
  float mag=hypotf(hypotf(a[0],a[1]),a[2]);
  if (mag<.72f || mag>1.3f) return;
  for (int i=0;i<3;i++) {
    gravity[i]+=.2f*(a[i]/mag-gravity[i]);
    if (!tiltReady) level[i]+=a[i]/mag;
  }
  if (!tiltReady) {
    if (++levelSamples<35) return;
    for (float &v:level) v/=levelSamples;
    tiltReady=true;
    if (prefs.getBytesLength("leftAxis")==sizeof(leftAxis)) {
      prefs.getBytes("leftAxis",leftAxis,sizeof(leftAxis));
    } else {
      // When mounted on a side wall its normal is lateral; otherwise try X.
      leftAxis[fabsf(level[2])<.55f ? 2 : 0]=1;
    }
  }
  float delta[3];
  for (int i=0;i<3;i++) delta[i]=gravity[i]-level[i];
  if (calibrating) {
    float n=hypotf(hypotf(delta[0],delta[1]),delta[2]);
    if (now-calibrationAt>1000 && n>.30f) {
      for (int i=0;i<3;i++) leftAxis[i]=delta[i]/n;
      prefs.putBytes("leftAxis",leftAxis,sizeof(leftAxis));
      calibrating=false;
    } else if (now-calibrationAt>12000) calibrating=false;
  }
  float lateral=0;
  for (int i=0;i<3;i++) lateral+=delta[i]*leftAxis[i];
  float drive=fabsf(lateral)<.045f ? 0 : constrain(-2.4f*lateral,-1.f,1.f);
  current+=.09f*(drive-current);
}

void controls() {
  static bool pressed;
  static unsigned long downAt;
  bool down = digitalRead(9) == LOW;
  if (down && !pressed) downAt = millis();
  if (!down && pressed && millis()-downAt >= 35) {
    if (millis()-downAt >= 6000 && sensorOK && tiltReady) {
      for (int i=0;i<3;i++) level[i]=gravity[i];
      calibrationAt=millis();
      calibrating=true;
    } else if (millis()-downAt >= 3000) {
      screenFlipped = !screenFlipped;
      tft.setRotation(screenFlipped ? 2 : 0);
      prefs.putBool("flipped", screenFlipped);
    } else if (millis()-downAt >= 800) {
      plants = (plants + 1) % 3;
      prefs.putUInt("plants", plants);
    } else {
      fishMode = (fishMode + 1) % 7;
      for (auto &p:food) p.owner=-1;
      prefs.putUInt("fish", fishMode);
    }
  }
  pressed = down;
  uint8_t event = 0;
  unsigned long now=millis();
  if (sensorOK && readRegs(0x30, &event, 1) && (event & 0x40)) registerTap(now);
  if (Serial.available()) {
    char cmd=Serial.read();
    if (cmd=='f') feed();
    if (cmd=='t') registerTap(now);
  }
  if (tapPending && now-tapAt>360) {tapPending=false; feed();}
  sampleMotion(now);
}

void drawPlants() {
  if (plants == 2) return;
  const int roots[] = {13,35,55,82,100,141,167,187,213,228};
  for (int i=0; i<10; i++) {
    if (plants == 1 && i%2) continue;
    int height = 16 + ((i*29+12)%54);
    int root = roots[i], x = root, y = 234;
    for (int j=1; j<=8; j++) {
      float u = j / 8.0f;
      int nx = root + u * (current*15*u + 7*sinf(seconds*1.1f + root*.04f + u*2) + (i%3-1)*5);
      int ny = 234 - u*height;
      frame.drawLine(x,y,nx,ny, i%3 ? leaf : moss);
      if (i%3==1) {
        frame.drawLine(x+1,y,nx+1,ny,0x258c);
        if (j%2) frame.fillTriangle(nx,ny,nx+5,ny-7,nx+2,ny-1,0x4ed3);
      } else if (i%3==2 && j%2) {
        int arm=(j%4==1 ? -1 : 1)*6;
        frame.drawLine(nx,ny,nx+arm,ny-5,0xd416);
        frame.drawLine(nx+arm,ny-5,nx+arm,ny-9,0xf53c);
        frame.drawPixel(nx+arm+1,ny-8,0xfdbf);
      } else if (j%2) {
        int tip = nx + ((j/2+i)%2 ? 1 : -1)*(7-j/2);
        frame.drawLine(nx,ny,tip,ny-6,moss);
        frame.drawLine(tip,ny-6,nx,ny-2,leaf);
      }
      x=nx; y=ny;
    }
  }
}

void swim(Fish &f, float dt, int index) {
  float rate = f.kind == 1 ? .23f : (f.kind == 2 ? .13f : .31f);
  float orbit = seconds*rate + f.phase;
  float targetX = 120 + 94*sinf(orbit);
  float targetY = 128 + 35*sinf(orbit*.81f + index);
  if (f.kind == 1) {
    orbit = seconds*.28f + .15f*index;
    targetX = 110 + 80*sinf(orbit) + (index-1)*14;
    targetY = 59 + 28*sinf(seconds*.23f) + 10*sinf(orbit*2 + index*2);
  }
  if (f.kind == 3) targetY += 28;
  if (f.kind==4) targetY=104+26*sinf(orbit*.76f);
  if (f.kind==5) targetY=83+32*sinf(orbit*.93f);
  if (f.kind==6) {
    targetX=126+72*sinf(seconds*.115f+f.phase)+current*10;
    targetY=103+43*sinf(seconds*.16f)+5*cosf(seconds*2.4f);
  }
  const float cruise[]={0,36,17,30,26,42,13};
  float maxSpeed=cruise[f.kind]*(1+.15f*sinf(seconds+f.phase));
  bool fleeing=seconds<f.escapeUntil;
  Pellet *chosen=nullptr;
  if (f.kind!=6 && !fleeing && seconds>=f.noticeAt) {
    float nearest=1e9;
    for (auto &p:food) {
      if (!p.active) continue;
      if (p.owner==index) {chosen=&p; break;}
      if (p.owner>=0) continue;
      float distance=hypotf(p.x-f.x,p.y-f.y);
      if (distance<nearest) {nearest=distance;chosen=&p;}
    }
    if (chosen) {
      chosen->owner=index;
      targetX=chosen->x;targetY=chosen->y;
      maxSpeed=cruise[f.kind]*1.7f;
      if (hypotf(targetX-f.x,targetY-f.y)<7) {
        chosen->active=false; bites++;
        f.awayX=f.x<120 ? 22+random(0,35) : 184+random(0,34);
        f.awayY=constrain(f.y+random(33,83),30.f,204.f);
        f.escapeUntil=seconds+1.15f;
        f.noticeAt=seconds+3.5f;
        fleeing=true;
      }
    }
  }
  if (fleeing) {
    targetX=f.awayX;targetY=f.awayY;
    maxSpeed=f.kind==6 ? 31 : 108;
  }
  float dx=targetX-f.x, dy=targetY-f.y;
  for (const auto &other:fish) {
    if (&other==&f || (fishMode && other.kind!=fishMode)) continue;
    float rx=f.x-other.x, ry=f.y-other.y, r=hypotf(rx,ry);
    if (r>.1f && r<18) {
      float push=(18-r)*.65f/r;
      dx+=rx*push; dy+=ry*push;
    }
  }
  float gain=fminf(fleeing ? 6.f : 2.6f, maxSpeed/fmaxf(1,hypotf(dx,dy)));
  f.x+=dx*gain*dt; f.y+=dy*gain*dt;
  if (fabsf(dx)>3) f.facing=dx>0 ? 1 : -1;
}

void drawFish(const Fish &f) {
  int x=lroundf(f.x), y=lroundf(f.y), d=f.facing;
  int beat=lroundf(2*sinf(seconds*(f.kind==2 ? 4 : 8)+f.phase));
  auto line=[&](int a,int b,int c,int e,uint16_t color) {
    frame.drawLine(x+d*a,y+b,x+d*c,y+e,color);
  };
  if (f.kind==6) {
    int pulse=lroundf(2*sinf(seconds*3+f.phase));
    int w=9+pulse;
    for (int i=-w;i<=w;i++) {
      int top=y-2-int((8-pulse)*sqrtf(fmaxf(0,1.f-float(i*i)/(w*w))));
      frame.drawFastVLine(x+i,top,y-top,0x5012);
      frame.drawPixel(x+i,top,lilac);
    }
    frame.drawFastHLine(x-w,y,2*w+1,0xf57f);
    for (int i=-2;i<=2;i++) {
      int px=x+i*3,py=y;
      for(int j=1;j<=4;j++) {
        int nx=x+i*3+int(2*sinf(seconds*3+j+i)+current*j);
        frame.drawLine(px,py,nx,y+3*j,i%2 ? aqua : lilac);
        px=nx;py=y+3*j;
      }
    }
    return;
  }
  if (f.kind==4 || f.kind==5) {
    bool clown=f.kind==4;
    uint16_t body=clown ? 0xfb85 : 0xff62;
    frame.fillTriangle(x-d*6,y,x-d*16,y-5+beat,x-d*16,y+5+beat,body);
    frame.fillRoundRect(x-10,y-6,21,13,6,body);
    if (clown) {
      for (int stripe : {-5,3}) {
        line(stripe,-5,stripe-1,4,0xffff);
        line(stripe+1,-5,stripe,5,0xffdf);
      }
    } else {
      frame.fillTriangle(x-d*5,y-4,x-d*2,y-11,x+5*d,y-4,0xfe80);
      line(-6,2,-1,4,0xfd42);
    }
    frame.fillCircle(x+6*d,y-2,2,0x0841);
    return;
  }
  if (f.kind==1) {
    line(-7,0,-2,-3,aqua); line(-2,-3,5,-2,aqua); line(5,-2,9,0,aqua);
    line(-7,1,1,3,coral); line(1,3,8,1,aqua); line(-5,0,4,0,0xdfff);
    line(-7,0,-12,-3+beat,coral); line(-12,3+beat,-7,0,coral);
  } else if (f.kind==2) {
    line(-7,-2,-4,-15,lilac); line(-4,-15,8,-5,lilac);
    line(8,-5,12,1,0xffde); line(12,1,3,6,0xffde);
    line(3,6,-5,14,lilac); line(-5,14,-7,-2,lilac);
    line(-7,-2,-14,-6+beat,lilac); line(-14,-6+beat,-13,5+beat,0x8b79);
    line(-13,5+beat,-7,1,lilac); line(-1,-9,-1,6,0x9bfe);
    line(4,-5,3,4,0x9bfe); line(4,6,1,17+beat,0xe65f);
  } else {
    line(-5,0,0,-4,gold); line(0,-4,6,-3,gold); line(6,-3,11,0,0xffdb);
    line(11,0,3,4,gold); line(3,4,-5,0,gold);
    line(-5,0,-16,-8+beat,coral); line(-16,-8+beat,-18,0+beat,gold);
    line(-18,beat,-16,8+beat,coral); line(-16,8+beat,-5,0,gold);
    line(-6,0,-15,beat,coral); line(-6,0,-14,-4+beat,0xfd50);
  }
  frame.drawPixel(x+d*(f.kind==1 ? 5 : 7),y-1,0xffff);
}

void setup() {
  Serial.begin(115200);
  pinMode(9,INPUT_PULLUP);
  prefs.begin("aquarium",false);
  fishMode=prefs.getUInt("fish",0)%7;
  plants=prefs.getUInt("plants",0)%3;
  Wire.begin(0,1);
  sensorOK=setupSensor();
  SPI.begin(4,-1,6,7);
  tft.init(panelWidth, panelHeight);
  screenFlipped = prefs.getBool("flipped", true);
  tft.setRotation(screenFlipped ? 2 : 0);
  tft.fillScreen(0);
}

void loop() {
  if (!frame.getBuffer()) { Serial.println("Frame buffer allocation failed"); delay(1000); return; }
  controls();
  unsigned long now=millis();
  if (now-lastFrame<40) {delay(2); return;}
  float dt=fminf(.12f,(now-lastFrame)*.001f);
  lastFrame=now;
  seconds+=dt;
  frame.fillScreen(0);
  for(int i=0;i<7;i++) {
    int y=230-int(fmodf(seconds*(9+i%3)+i*37,220));
    int x=22+(i*67)%194+3*sinf(seconds+i);
    frame.drawCircle(x,y,1+i%2,0x12aa);
  }
  for (auto &p : food) if (p.active) {
    p.y+=dt*14; p.x=constrain(p.x+dt*(current*33+3*sinf(seconds+p.y*.1f)),12.f,228.f);
    if (p.y>230) p.active=false;
    else frame.fillCircle(p.x,p.y,2,gold);
  }
  for (int i=0;i<int(sizeof(fish)/sizeof(fish[0]));i++) if (!fishMode || fishMode==fish[i].kind) {
    swim(fish[i],dt,i);
    drawFish(fish[i]);
  }
  drawPlants();
  if (calibrating) {frame.setCursor(65,9);frame.setTextColor(aqua);frame.print("TILT LEFT");}
  tft.drawRGBBitmap(0, sceneTop, frame.getBuffer(), sceneSize, sceneSize);
  frames++;
  if (now-reportAt>=3000) {
    Serial.printf("CyberAquarium frames=%u mode=%u plants=%u sensor=%02X ready=%d feeds=%u rotation=%u bites=%u scares=%u flow=%.2f\n",
                  frames,fishMode,plants,sensorId,sensorOK,meals,tft.getRotation()*90U,bites,scares,current);
    reportAt=now;
  }
}
