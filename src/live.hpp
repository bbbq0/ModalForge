#pragma once
#include "audio.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <thread>
#include <memory>

namespace mf {
struct Beat { Kick impulse{},loss{}; Forces forces; };
using Track=std::vector<Beat>;
// Only the audio worker owns the running oscillator state. The UI produces impulses.
class Live {
    static constexpr int frames=400, slots=32;
    HWAVEOUT device=nullptr;
    HANDLE event=nullptr;
    struct Buffer { WAVEHDR header{}; int16_t pcm[frames*2]{}; Kick meter{}; int tick=-1; };
    Buffer buffers[4];
    Synth synth;
    bool silentTest;
    std::atomic<unsigned> signal{0};
    std::thread worker;
    std::atomic<bool> stop{false}, failed{false};
    std::atomic<unsigned> read{0},write{0},played{0};
    struct Event {Kick kick;bool clear;};
    Event queue[slots]{};
    std::shared_ptr<const Track> track;
    std::atomic<int> cursor{-1},seek{-1},speed{1};
    std::atomic<bool> hold{false};
    std::atomic<int> solo{-1};
    std::atomic<double> level[maxModes]{};
    int count;
    void loop(){
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
        unsigned i=0;
        int tick=0,sub=0;
        while(!stop){
            Buffer& b=buffers[i%4];
            if(b.header.dwFlags&WHDR_INQUEUE){
                WaitForSingleObject(event,25);
                continue;
            }
            // A returned waveOut block has actually sounded. Publish its envelope.
            if(i>=4)cursor=b.tick;
            if(i>=4)for(int k=0;k<count;++k)level[k].store(b.meter[k],std::memory_order_relaxed);
            unsigned r=read.load(std::memory_order_relaxed);
            unsigned w=write.load(std::memory_order_acquire);
            while(r!=w){
                auto& e=queue[r%slots];
                if(e.clear)synth.clear();
                synth.add(e.kick);++r;
            }
            read.store(r,std::memory_order_release);
            if(!track)synth.block(b.pcm,frames,solo.load());
            else{
                int jump=seek.exchange(-1);
                if(jump>=0){tick=jump;sub=0;synth.clear();}
                for(int j=0;j<frames;j+=200){
                    b.tick=std::min(tick,int(track->size())-1);
                    if(hold){std::fill_n(b.pcm+2*j,400,int16_t(0));continue;}
                    if(tick<int(track->size())){
                        auto& step=(*track)[tick];
                        if(!sub)synth.add(step.impulse);
                        synth.block(b.pcm+2*j,200,solo.load(),&step.loss,sub?nullptr:&step.forces);
                        if(++sub>=speed){sub=0;++tick;}
                    }else synth.block(b.pcm+2*j,200,solo.load(),&track->back().loss);
                }
            }
            b.meter=synth.envelope();
            if(silentTest){
                bool nonzero=false;
                for(auto& v:b.pcm){nonzero|=(v!=0);v=0;}
                if(nonzero)++signal;
            }
            if(waveOutWrite(device,&b.header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){failed=true;break;}
            ++i;
            played.store(i);
        }
    }
    void close(){
        stop=true;
        if(event)SetEvent(event);
        if(worker.joinable())worker.join();
        if(device){
            waveOutReset(device);
            for(auto& b:buffers) if(b.header.dwFlags&WHDR_PREPARED)
                waveOutUnprepareHeader(device,&b.header,sizeof(WAVEHDR));
            waveOutClose(device);
        }
        if(event)CloseHandle(event);
    }
public:
    explicit Live(const Bank& b,bool muted=false,std::shared_ptr<const Track> playback={},int slow=1):synth(b),silentTest(muted),track(std::move(playback)),speed(slow),count(int(b.tones.size())){
        for(auto& x:level)x.store(0);
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,rate,rate*4,4,16,0};
        event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        try {
            if(!event || waveOutOpen(&device,WAVE_MAPPER,&fmt,DWORD_PTR(event),0,CALLBACK_EVENT))
                throw std::runtime_error("No 48 kHz stereo output device");
            for(auto& buf:buffers){
                buf.header.lpData=reinterpret_cast<char*>(buf.pcm);
                buf.header.dwBufferLength=sizeof(buf.pcm);
                if(waveOutPrepareHeader(device,&buf.header,sizeof(WAVEHDR)))
                    throw std::runtime_error("Cannot prepare audio stream");
            }
            worker=std::thread([this]{loop();});
        } catch(...){close();throw;}
    }
    ~Live(){close();}
    void pause(bool flag){hold=flag;}
    void jump(int tick){seek=tick;}
    int position()const{return cursor.load();}
    void slow(int n){speed=n;}
    void isolate(int i){solo.store(i);}
    Kick envelope() const {
        Kick result{};
        for(int i=0;i<count;++i)result[i]=level[i].load(std::memory_order_relaxed);
        return result;
    }
    bool push(const Kick& k,bool clear=false){
        unsigned w=write.load(std::memory_order_relaxed);
        if(failed || w-read.load(std::memory_order_acquire)>=slots)return false;
        queue[w%slots]={k,clear};
        write.store(w+1,std::memory_order_release);
        return true;
    }
    unsigned signalBlocks()const{return signal.load();}
    unsigned blocks()const{return played.load();}
};
}
