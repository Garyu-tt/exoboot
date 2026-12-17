#include "companion/package.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool ok,const char* reason) {if(!ok)throw std::runtime_error(reason);}
int main(int argc,char** argv) {
    try {
        require(argc==2,"Usage: ExobootPackageTests fixture-directory");
        const std::vector<std::uint8_t> abc={'a','b','c'};
        require(companion::HexDigest(companion::Sha256(abc))==
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA256 known vector failed");
        unsigned accepted=0,rejected=0;
        for(const auto& item:std::filesystem::directory_iterator(argv[1])) {
            if(item.path().extension()!=".zip")continue;
            const auto name=item.path().filename().string();
            std::ifstream in(item.path(),std::ios::binary);
            std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(in)),{});
            bool valid=false;double last=-1;
            try {
                auto result=companion::ValidatePackage(b,[&](double p){require(p>=last&&p<=1,"Progress not monotonic");last=p;});
                valid=true;
                require(result.nyx_image.size()==1024,"Wrong decoded image size");
                require(result.source_commit==std::string(40,'a'),"Wrong provenance");
                require(!result.publisher_authenticated&&!result.hardware_compatibility_verified,"Untrusted package became trusted");
                require(last==1.,"Missing completion progress");
            }catch(const std::exception& e){
                if(name.rfind("valid-",0)==0){std::cerr<<name<<": "<<e.what()<<'\n';throw;}
            }
            if(name.rfind("valid-",0)==0){require(valid,"Valid package rejected");++accepted;}
            else {require(!valid,"Malformed package accepted");++rejected;}
        }
        require(accepted==4&&rejected>=12,"Fixture coverage missing");
        // Boundaries and random malformed inputs do not allocate by attacker size.
        for(std::size_t size=0;size<512;++size) {
            std::vector<std::uint8_t> b(size,0xa5);bool denied=false;
            try{(void)companion::ValidatePackage(b);}catch(...){denied=true;}
            require(denied,"Random malformed ZIP accepted");
        }
        std::cout<<"PASS: "<<accepted<<" accepted, "<<rejected<<" rejected, 512 boundary cases; SHA256 vector\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
