#include "companion/package.hpp"
#include "companion/protocol.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
// Offline Linux regression tests only. The Windows executable uses BCrypt.
#include <openssl/sha.h>
#endif
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
extern "C" {
#include "puff.h"
}

namespace companion {
namespace {
constexpr std::size_t kLimit = 16U * 1024U * 1024U;
[[noreturn]] void Bad(const char* message) { throw std::runtime_error(message); }
void Bounds(std::span<const std::uint8_t> b, std::size_t p, std::size_t n) {
    if (p > b.size() || n > b.size() - p) Bad("Truncated ZIP structure");
}
std::uint16_t U16(std::span<const std::uint8_t> b, std::size_t p) {
    Bounds(b,p,2); return std::uint16_t(b[p] | (std::uint16_t(b[p+1])<<8));
}
std::uint32_t U32(std::span<const std::uint8_t> b, std::size_t p) {
    Bounds(b,p,4); return std::uint32_t(b[p]) | (std::uint32_t(b[p+1])<<8) |
        (std::uint32_t(b[p+2])<<16) | (std::uint32_t(b[p+3])<<24);
}
bool Hex(std::string_view s, std::size_t count) {
    return s.size()==count && std::all_of(s.begin(),s.end(),[](char c) {
        return (c>='0'&&c<='9')||(c>='a'&&c<='f');
    });
}
struct Entry {
    std::string name;
    std::uint16_t flags{},method{};
    std::uint32_t crc{},compressed{},expanded{},offset{};
};
std::map<std::string,std::vector<std::uint8_t>> Unzip(std::span<const std::uint8_t> b,
    const std::function<void(double)>& progress) {
    if (b.size()<22 || b.size()>kLimit) Bad("ZIP size must be between 22 bytes and 16 MiB");
    const std::set<std::string> expected={"exoboot-payload.bin","bootloader/sys/exoboot-nyx.bin",
        "README.txt","SHA256SUMS.txt"};
    std::size_t eocd=b.size(), floor=b.size()>65557?b.size()-65557:0;
    for (std::size_t p=b.size()-22;;--p) {
        if (U32(b,p)==0x06054b50 && p+22+U16(b,p+20)==b.size()) { eocd=p;break; }
        if (p==floor) break;
    }
    if (eocd==b.size()) Bad("ZIP end record missing or trailing data");
    if (U16(b,eocd+4)||U16(b,eocd+6)||U16(b,eocd+8)!=4||U16(b,eocd+10)!=4)
        Bad("Expected the four-file Exoboot overlay; multi-disk and ZIP64 are unsupported");
    const std::size_t cd_size=U32(b,eocd+12), cd=U32(b,eocd+16);
    if (cd>eocd || cd_size!=eocd-cd) Bad("Invalid ZIP central directory");
    std::vector<Entry> entries;
    std::set<std::string> names;
    std::size_t p=cd,total=0;
    for (unsigned i=0;i<4;++i) {
        Bounds(b,p,46);
        if(U32(b,p)!=0x02014b50) Bad("Invalid ZIP entry");
        Entry e;
        e.flags=U16(b,p+8);e.method=U16(b,p+10);e.crc=U32(b,p+16);
        e.compressed=U32(b,p+20);e.expanded=U32(b,p+24);e.offset=U32(b,p+42);
        const auto name_len=U16(b,p+28),extra=U16(b,p+30),comment=U16(b,p+32);
        const std::size_t span=46U+name_len+extra+comment;
        Bounds(b,p,span);
        if(span>eocd-p) Bad("ZIP directory extends beyond its boundary");
        e.name.assign(reinterpret_cast<const char*>(b.data()+p+46),name_len);
        if(!expected.contains(e.name)||!names.insert(e.name).second)
            Bad("Unexpected, unsafe, or duplicate member in Exoboot overlay");
        if((e.flags & ~0x0800U)!=0 || (e.method!=0 && e.method!=8) || U16(b,p+34)!=0)
            Bad("Encrypted ZIP, data descriptors, and unsupported compression are rejected");
        const auto mode=(U32(b,p+38)>>16)&0170000U;
        if(mode!=0 && mode!=0100000U) Bad("ZIP symlinks and non-regular members are rejected");
        if(!e.expanded || !e.compressed || e.expanded>kLimit-total)
            Bad("Empty member or expanded ZIP size exceeds 16 MiB");
        total+=e.expanded;
        entries.push_back(e);p+=span;
    }
    if(p!=eocd || names!=expected) Bad("Unexpected ZIP directory data");
    std::sort(entries.begin(),entries.end(),[](auto& a,auto& c){return a.offset<c.offset;});
    std::map<std::string,std::vector<std::uint8_t>> files;
    std::size_t end=0,index=0;
    for(const auto& e:entries) {
        const std::size_t q=e.offset;
        Bounds(b,q,30);
        if(q!=end || U32(b,q)!=0x04034b50) Bad("ZIP local records overlap or hide extra data");
        if(U16(b,q+6)!=e.flags||U16(b,q+8)!=e.method||U32(b,q+14)!=e.crc||
           U32(b,q+18)!=e.compressed||U32(b,q+22)!=e.expanded)
            Bad("ZIP local and central records disagree");
        const auto nl=U16(b,q+26),extra=U16(b,q+28);
        Bounds(b,q+30,std::size_t(nl)+extra);
        if(std::string_view(reinterpret_cast<const char*>(b.data()+q+30),nl)!=e.name)
            Bad("ZIP local filename mismatch");
        const std::size_t data=q+30+nl+extra;
        if(data>cd || e.compressed>cd-data) Bad("ZIP data overlaps directory");
        std::vector<std::uint8_t> out(e.expanded);
        if(e.method==0) {
            if(e.compressed!=e.expanded) Bad("Stored ZIP member size mismatch");
            std::copy_n(b.data()+data,e.expanded,out.data());
        } else {
            unsigned long written=e.expanded,consumed=e.compressed;
            // Upstream puff lazily initializes fixed Huffman tables. Serialize
            // calls so that even concurrent external users cannot race it.
            static std::mutex inflate_mutex;
            std::lock_guard guard(inflate_mutex);
            if(puff(out.data(),&written,b.data()+data,&consumed)!=0 ||
                written!=e.expanded || consumed!=e.compressed) Bad("Invalid or truncated DEFLATE stream");
        }
        if(protocol::crc32(out)!=e.crc) Bad("ZIP member CRC32 mismatch");
        files.emplace(e.name,std::move(out));
        end=data+e.compressed;
        if(progress)progress(.1+.55*double(++index)/4.);
    }
    if(end!=cd) Bad("Unexpected bytes before ZIP directory");
    return files;
}
}

std::array<std::uint8_t,32> Sha256(std::span<const std::uint8_t> b) {
#ifdef _WIN32
    struct Algorithm {
        BCRYPT_ALG_HANDLE value{};
        ~Algorithm(){if(value)BCryptCloseAlgorithmProvider(value,0);}
    } alg;
    std::array<std::uint8_t,32> digest{};
    if(BCryptOpenAlgorithmProvider(&alg.value,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)
        Bad("Windows SHA-256 provider unavailable");
    DWORD object_size=0,got=0;
    if(BCryptGetProperty(alg.value,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&object_size),
        sizeof(object_size),&got,0)<0 || got!=sizeof(object_size) ||
        object_size==0 || object_size>1024U*1024U)
        Bad("Windows SHA-256 provider returned invalid object bounds");
    std::vector<std::uint8_t> object(object_size);
    // The hash is destroyed before its backing object storage, including on
    // allocation or provider exceptions. The algorithm handle is closed last.
    struct Hash {
        BCRYPT_HASH_HANDLE value{};
        ~Hash(){if(value)BCryptDestroyHash(value);}
    } hash;
    bool ok=BCryptCreateHash(alg.value,&hash.value,object.data(),object_size,nullptr,0,0)>=0;
    if(ok && !b.empty()) ok=b.size()<=std::numeric_limits<ULONG>::max() &&
        BCryptHashData(hash.value,const_cast<PUCHAR>(b.data()),static_cast<ULONG>(b.size()),0)>=0;
    if(ok)ok=BCryptFinishHash(hash.value,digest.data(),static_cast<ULONG>(digest.size()),0)>=0;
    if(!ok)Bad("SHA-256 calculation failed");
    return digest;
#else
    std::array<std::uint8_t,32> digest{};
    if(!SHA256(b.data(),b.size(),digest.data()))Bad("Test SHA-256 calculation failed");
    return digest;
#endif
}
std::string HexDigest(std::span<const std::uint8_t> bytes) {
    constexpr char hex[]="0123456789abcdef";
    std::string s; s.reserve(bytes.size()*2);
    for(auto b:bytes){s+=hex[b>>4];s+=hex[b&15];}return s;
}
UpdatePackage ValidatePackage(std::span<const std::uint8_t> bytes,
    const std::function<void(double)>& progress) {
    if(progress)progress(0.);
    auto files=Unzip(bytes,progress);
    const auto& manifest=files.at("SHA256SUMS.txt");
    if(manifest.size()>4096)Bad("SHA256SUMS manifest too large");
    std::istringstream input(std::string(manifest.begin(),manifest.end()));
    std::string line;std::set<std::string> seen;
    while(std::getline(input,line)) {
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.size()<67||line.substr(64,2)!="  "||!Hex(std::string_view(line).substr(0,64),64))
            Bad("Malformed SHA256SUMS manifest");
        const auto name=line.substr(66);
        if(name=="SHA256SUMS.txt"||!files.contains(name)||!seen.insert(name).second)
            Bad("Unexpected or duplicate SHA256SUMS entry");
        if(HexDigest(Sha256(files.at(name)))!=line.substr(0,64)) Bad("SHA-256 integrity mismatch");
    }
    if(seen.size()!=3)Bad("SHA256SUMS must cover every payload and README");
    const auto& readme=files.at("README.txt");
    if(readme.size()>65536)Bad("README exceeds expected limit");
    const std::string text(readme.begin(),readme.end());
    constexpr std::string_view label="Source commit: ";
    const auto at=text.find(label);
    if(at==std::string::npos||!Hex(std::string_view(text).substr(at+label.size(),40),40))
        Bad("Package does not contain a full source commit identifier");
    const auto stop=at+label.size()+40;
    if(stop<text.size()&&text[stop]!='\r'&&text[stop]!='\n')Bad("Invalid source commit identifier");
    auto& nyx=files.at("bootloader/sys/exoboot-nyx.bin");
    if(nyx.size()<160||nyx.size()>2U*1024U*1024U)Bad("Nyx image size is outside firmware bounds");
    if(!std::equal(nyx.begin()+0x98,nyx.begin()+0x9c,reinterpret_cast<const std::uint8_t*>("GCTC")))
        Bad("Nyx image has no expected GCTC magic");
    const auto profile=nyx[0x9f];
    if(profile!=0x53&&profile!=0x4e&&profile!=0)Bad("Unrecognized Nyx profile tag");
    UpdatePackage result;
    result.image_sha256=Sha256(nyx);
    result.image_hash_text=HexDigest(result.image_sha256);
    result.archive_sha256=HexDigest(Sha256(bytes));
    result.source_commit=text.substr(at+label.size(),40);
    result.profile=profile==0x53?"Safe":profile==0x4e?"Native":"Native (legacy tag)";
    result.nyx_image=std::move(nyx);
    if(progress)progress(1.);
    return result;
}
UpdatePackage ReadAndValidatePackage(const std::wstring& path,
    const std::function<void(double)>& progress) {
    // Open once; determine size on the same stream rather than re-opening by
    // path after a check. The UI never retains an installable path alone.
    std::ifstream file(std::filesystem::path(path),std::ios::binary|std::ios::ate);
    if(!file)Bad("Cannot open selected archive");
    const auto end=file.tellg();
    if(end<22||end>static_cast<std::streamoff>(kLimit))Bad("Archive size exceeds 16 MiB or is empty");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        Bad("Cannot read entire selected archive");
    return ValidatePackage(bytes,progress);
}
}
