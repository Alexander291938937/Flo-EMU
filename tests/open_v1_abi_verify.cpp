#include "win32.cpp"
#include <iostream>
static void require(bool p,const char* why){if(!p)throw std::runtime_error(why);}
int main(int argc,char**argv)try{
 require(argc==4,"usage: verify <rom> <k7> <out>");App app;auto& m=app.machine;
 auto out=std::filesystem::u8path(argv[3]);app.openRom({std::filesystem::u8path(argv[1])});
 require(app.isOpenRom()&&flo::hasOpenPc128V1Menu(m.bus.firmware)&&!app.experimentalRom,"new OPEN firmware not recognized");
 auto tick=[&](unsigned n){for(unsigned i=0;i<n;++i)app.runFrame(true);};
 auto snap=[&](const char* n){app.renderCurrent();const auto& pixels=app.displayPixels();const auto png=flo::encodePng(app.crt.draw(pixels,{0,0,0,0},app.displayWidth(),app.displayRows()),app.displayWidth(),app.displayRows()*2);std::ofstream f(out/n,std::ios::binary);f.write(reinterpret_cast<const char*>(png.data()),png.size());};
 tick(200);snap("menu.png");
 app.basic(2);tick(100);snap("basic10.png");
 app.basic(4);tick(100);snap("monitor.png");
 app.basic(5);tick(100);snap("params.png");
 require(!app.openTape(std::filesystem::u8path(argv[2]),true),"unexpected direct load");
 require(app.autoplayFrame==0,"unexpected original BASIC command");
 std::uint64_t parked=0;std::uint64_t title=0,level=0;bool resumed=false;
 for(unsigned i=0;i<50000;++i){
  auto fire=title&&m.bus.frames>=title+4000&&m.bus.frames<title+4050;
  app.keyboardButtons=fire?191:255;m.bus.keys[0]=fire?16:0;
  app.runFrame(true);
  if(!title&&m.bus.peek(0x31e0)==0xa5&&!m.bus.tapeMotorOn()){title=m.bus.frames;parked=m.bus.position;}
  if(title&&m.bus.frames==title+3000){snap("turrican-title.png");require(m.bus.sys2==0xa0||m.bus.sys2==0xe0,"screen page not selected");}
  if(title&&m.bus.frames==title+3999)require(m.bus.position==parked,"drift while menu parked");
  if(title&&m.bus.position>parked)resumed=true;
  if(resumed&&!level&&m.bus.peek(0x31e0)==0xa5&&!m.bus.tapeMotorOn())level=m.bus.frames;
  if(level&&m.bus.frames==level+1000){snap("turrican-level.png");require(!m.bus.audio.enabled,"audio enabled");tick(100);break;}
 }
 require(title&&resumed&&level,"world failed to load");
 std::cout<<"PASS actual App openRom, menu shortcuts, openTape, parked and resumed, world; frames "<<title<<" "<<level<<"\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
