#pragma once
#include <array>
#include <vector>
#include <string>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace ember {
enum class Cue {Click,Pick,Return,Draw,Slash,Hit,Block,Poison,Turn,Win,Lose,Preview,Cleanse,Heavy,Shatter,Greatsword,Flask,Bulwark,Bubble,Forge,Brew,Dash,Cleave,Pierce,ShatterStrike,SporeRain,Needle,Extract,Ignite,Catalyze,Twin,Discovery,Record,Count};
inline const char* cueFile(Cue cue){static const char* names[]={"click.wav","pick.wav","return.wav","draw.wav","slash.wav","hit.wav","block.wav","poison.wav","turn.wav","win.wav","lose.wav","preview.wav","cleanse.wav","heavy.wav","shatter.wav","greatsword.wav","flask.wav","bulwark.wav","bubble.wav","forge.wav","brew.wav","dash.wav","cleave.wav","pierce.wav","shatterstrike.wav","sporerain.wav","needle.wav","extract.wav","ignite.wav","catalyze.wav","twin.wav","discovery.wav","record.wav"};return names[static_cast<int>(cue)];}
inline std::vector<float> readWave(const std::filesystem::path& path){std::ifstream file(path,std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});if(bytes.size()<44||bytes.size()>1024*1024)throw std::runtime_error("Invalid wave file");
    auto word=[&](size_t i){if(i+2>bytes.size())throw std::runtime_error("Short wave");return unsigned(bytes[i])|(unsigned(bytes[i+1])<<8);};
    auto dword=[&](size_t i){if(i+4>bytes.size())throw std::runtime_error("Short wave");return uint32_t(bytes[i])|(uint32_t(bytes[i+1])<<8)|(uint32_t(bytes[i+2])<<16)|(uint32_t(bytes[i+3])<<24);};
    auto tag=[&](size_t i,const char* text){return i+4<=bytes.size()&&std::equal(bytes.begin()+i,bytes.begin()+i+4,text);};
    if(!tag(0,"RIFF")||!tag(8,"WAVE")){throw std::runtime_error("Not PCM wave");}bool format=false;std::vector<float> out;
    for(size_t pos=12;pos+8<=bytes.size();){uint32_t n=dword(pos+4);size_t begin=pos+8;if(n>bytes.size()-begin)throw std::runtime_error("Truncated wave");
        if(tag(pos,"fmt ")){if(n<16||word(begin)!=1||word(begin+2)!=1||dword(begin+4)!=22050||word(begin+14)!=16)throw std::runtime_error("Expected 22050Hz mono PCM16");format=true;}
        if(tag(pos,"data")){if(n%2)throw std::runtime_error("Odd PCM data");out.reserve(n/2);for(size_t i=begin;i<begin+n;i+=2)out.push_back(int16_t(word(i))/32768.f);}
        pos=begin+n+(n&1u);
    }if(!format||out.empty())throw std::runtime_error("Missing wave samples");return out;
}
class SoundMixer {
    std::array<std::vector<float>,static_cast<size_t>(Cue::Count)> samples_;
    struct Voice{size_t sound,cursor;};std::vector<Voice> voices_;
public:
    void load(const std::filesystem::path& directory){for(size_t i=0;i<samples_.size();++i)samples_[i]=readWave(directory/cueFile(static_cast<Cue>(i)));}
    void play(Cue cue){size_t index=static_cast<size_t>(cue);if(index>=samples_.size()||samples_[index].empty())return;if(voices_.size()>=12)voices_.erase(voices_.begin());voices_.push_back({index,0});}
    void clear(){voices_.clear();}
    size_t active()const{return voices_.size();}
    void render(int16_t* output,size_t count,int volume,bool enabled=true){if(!enabled){clear();std::fill(output,output+count,0);return;}float gain=std::clamp(volume,0,100)/100.f;
        for(size_t i=0;i<count;++i){float sum=0;for(auto& v:voices_)if(v.cursor<samples_[v.sound].size())sum+=samples_[v.sound][v.cursor++];output[i]=int16_t(std::clamp(sum*gain,-.92f,.92f)*32767);}
        voices_.erase(std::remove_if(voices_.begin(),voices_.end(),[&](const Voice& v){return v.cursor>=samples_[v.sound].size();}),voices_.end());
    }
};
}
