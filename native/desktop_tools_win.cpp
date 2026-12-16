#include "desktop_tools_win.hpp"
#include <algorithm>
#include <array>
#include <bcrypt.h>
#include <shlobj.h>
#include <stdexcept>

namespace flo {
std::wstring clipboardText(HWND owner) {
    if (!OpenClipboard(owner)) throw std::runtime_error("Impossibile aprire gli appunti.");
    struct Close { ~Close() { CloseClipboard(); } } close;
    const auto object=GetClipboardData(CF_UNICODETEXT);
    if (!object) throw std::runtime_error("Appunti senza testo.");
    const auto* data=static_cast<const wchar_t*>(GlobalLock(object));
    if (!data) throw std::runtime_error("Impossibile leggere gli appunti.");
    struct Unlock { HANDLE handle; ~Unlock(){ GlobalUnlock(handle); } } unlock{object};
    const auto count=std::min<std::size_t>(8193,GlobalSize(object)/sizeof(wchar_t));
    const auto* end=std::find(data,data+count,L'\0');
    if (end==data+count) throw std::runtime_error("Massimo 8192 caratteri.");
    return {data,end};
}
std::filesystem::path localStatePath(const Bytes& encodedState) {
    if (encodedState.size()<8 || !std::equal(encodedState.begin(),encodedState.begin()+6,"PC128S") ||
        encodedState.size()<8+std::size_t(encodedState[7]))
        throw std::runtime_error("Identita del salvataggio non valida.");
    wchar_t profile[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr,CSIDL_PROFILE,nullptr,SHGFP_TYPE_CURRENT,profile)))
        throw std::runtime_error("Profilo Windows non disponibile.");
    const auto root=std::filesystem::path(profile)/L".flo-emu";
    BCRYPT_ALG_HANDLE alg{};
    if (BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)
        throw std::runtime_error("SHA-256 non disponibile.");
    struct Alg { BCRYPT_ALG_HANDLE value; ~Alg(){ BCryptCloseAlgorithmProvider(value,0); } } close{alg};
    DWORD size{}, returned{};
    if (BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof size,&returned,0)<0)
        throw std::runtime_error("SHA-256 non disponibile.");
    Bytes storage(size);
    BCRYPT_HASH_HANDLE hash{};
    if (BCryptCreateHash(alg,&hash,storage.data(),size,nullptr,0,0)<0)
        throw std::runtime_error("Impossibile calcolare il nome del salvataggio.");
    struct Hash { BCRYPT_HASH_HANDLE value; ~Hash(){ BCryptDestroyHash(value); } } closeHash{hash};
    std::array<std::uint8_t,32> digest{};
    if (BCryptHashData(hash,const_cast<PUCHAR>(encodedState.data()+8),encodedState[7],0)<0 ||
        BCryptFinishHash(hash,digest.data(),static_cast<ULONG>(digest.size()),0)<0)
        throw std::runtime_error("Impossibile calcolare il nome del salvataggio.");
    constexpr wchar_t hex[]=L"0123456789abcdef";
    std::wstring name;
    for (auto v:digest) { name+=hex[v>>4];name+=hex[v&15]; }
    std::filesystem::create_directories(root);
    return root/(name+L".state");
}
}
