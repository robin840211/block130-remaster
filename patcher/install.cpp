#include "patcher.h"
#include <bcrypt.h>
#include <fstream>
#include <sstream>
#include <map>
#include <vector>
#include "miniz.h"

using namespace std;
using Bytes = string;
static void check(bool ok, const char* reason) {
    if (!ok) throw runtime_error(reason);
}

static Bytes resource(int id) {
    auto res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    auto ptr = LockResource(LoadResource(nullptr, res));
    check(ptr != nullptr, "Missing embedded resource.");
    return {static_cast<const char*>(ptr), SizeofResource(nullptr, res)};
}

wstring licenses() {
    wstring all;
    for (int id : {TERMS, CNC, BUNDLED, MINIZ_LICENSE}) {
        all += id == TERMS ? L"BLOCK Remaster\r\n" : id == CNC ? L"cnc-ddraw\r\n" :
               id == BUNDLED ? L"cnc-ddraw components\r\n" : L"miniz\r\n";
        auto data = resource(id);
        wstring buf(data.size(), 0);
        int n = MultiByteToWideChar(CP_UTF8, 0, data.data(), int(data.size()), buf.data(), int(buf.size()));
        buf.resize(n);
        for (auto c : buf) {
            if (c == '\n') all += '\r';
            if (c != '\r') all += c;
        }
        all += L"\r\n\r\n";
    }
    return all;
}

static string hashOf(const Bytes& data) {
    unsigned char digest[32];
    check(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
        (PUCHAR)data.data(), ULONG(data.size()), digest, sizeof digest) == 0, "SHA-256 failed.");
    string hex;
    for (auto b : digest) {
        hex += "0123456789abcdef"[b >> 4];
        hex += "0123456789abcdef"[b & 15];
    }
    return hex;
}

static Bytes readFile(const fs::path& file, size_t limit) {
    ifstream input(file, ios::binary | ios::ate);
    auto size = input.tellg();
    check(size >= 0 && size_t(size) <= limit, "File unavailable or too large.");
    Bytes data(size_t(size), 0);
    check(bool(input.seekg(0).read(data.data(), size)), "Cannot read file.");
    return data;
}

constexpr auto originalHash = "1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea";
constexpr auto patchedHash = "c3c4dc5118a39f513c2660f09607f831b78d25d96ef2ab7b2d58388244f07184";

bool arcadeFolder(const fs::path& wave) {
    try {
        return fs::is_regular_file(wave/"ball.wav") &&
            hashOf(readFile(wave/"ball.wav",64u<<20))==
            "81728d8237dcb05838fb36627d2a59e14fa2216fcc0470ea35576c4005987550";
    } catch (const exception&) { return false; }
}

bool supported(const fs::path& folder) {
    try {
        return !folder.empty() && hashOf(readFile(folder / "block130.exe",311296)) == originalHash;
    } catch (const exception&) { return false; }
}

static Bytes patch(const fs::path& folder) {
    using namespace std::string_literals;
    auto exe = readFile(folder / "block130.exe",311296);
    check(hashOf(exe) == originalHash, "Select the original BLOCK 1.30 folder.");
    auto edit = [&](size_t at, const Bytes& before, const Bytes& after) {
        check(before.size() == after.size() && exe.compare(at,before.size(),before)==0, "Patch mismatch.");
        exe.replace(at,before.size(),after);
    };
    edit(0x1A05C, "DDRAW.dll\0"s, "B130D.dll\0"s);
    edit(0x8ECA, "\x68\x00\x00\x08\x90"s, "\x68\x00\x00\xcf\x00"s);
    edit(0x906C, "\xa1\x30\xaf\x4b\x00"s, "\xa1\x3c\xaf\x4b\x00"s);
    check(hashOf(exe)==patchedHash, "Unexpected patch result.");
    return exe;
}

static const char* sounds[] = {
    "ball.wav","bgm.wav","big.wav","block.wav","block2.wav","change.wav","clear.wav",
    "close.wav","ending.wav","error.wav","gameover.wav","item.wav","mugen.wav",
    "nameentry.wav","open.wav","pad.wav","ranking.wav","reverse.wav","small.wav","title.wav"
};
using Pack = map<string,Bytes>;
static Pack loadPack(const fs::path& path) {
    Pack pack;
    size_t remaining = 64u << 20;
    auto add = [&](const char* name, Bytes data) {
        check(data.size() >= 12 && data.compare(0,4,"RIFF")==0 && data.compare(8,4,"WAVE")==0,
              "Invalid WAV.");
        remaining -= data.size();
        check(pack.emplace(name,std::move(data)).second,"Duplicate WAV.");
    };
    if (fs::is_directory(path)) {
        for (auto name : sounds)
            if (fs::is_regular_file(path/name)) add(name,readFile(path/name,remaining));
    } else {
        auto data = readFile(path,64u << 20);
        struct Reader {
            mz_zip_archive zip{};
            ~Reader() { mz_zip_reader_end(&zip); }
        } reader;
        auto z = &reader.zip;
        check(mz_zip_reader_init_mem(z,data.data(),data.size(),0)!=0,"Invalid ZIP.");
        for (mz_uint i=0; i<mz_zip_reader_get_num_files(z); ++i) {
            mz_zip_archive_file_stat info{};
            check(mz_zip_reader_file_stat(z,i,&info)!=0,"Invalid ZIP entry.");
            if (info.m_is_directory) continue;
            // Never use archive paths as output paths.
            string base(info.m_filename);
            base.erase(0,base.find_last_of("/\\")+1);
            for (auto name : sounds) if (!_stricmp(base.c_str(),name)) {
                check(info.m_uncomp_size <= remaining,"Pack too large.");
                Bytes wav(size_t(info.m_uncomp_size),0);
                check(mz_zip_reader_extract_to_mem(z,i,wav.data(),wav.size(),0)!=0,"WAV extraction failed.");
                add(name,std::move(wav));
            }
        }
    }
    check(!pack.empty(),"No game WAV files.");
    return pack;
}

static void writeFile(const fs::path& file, const Bytes& data) {
    ofstream stream(file,ios::binary);
    stream.write(data.data(),data.size());
    stream.close();
    check(bool(stream),"Cannot write output. Check folder permissions and free space.");
}

wstring install(const Paths& paths) {
    check(!paths[0].empty() && !paths[1].empty(),"Choose both folders.");
    auto source = fs::canonical(paths[0]);
    auto out = fs::weakly_canonical(fs::absolute(paths[1]));
    auto exe = patch(source);
    auto legacyPath = (out / "").wstring();
    int length = WideCharToMultiByte(CP_ACP,0,legacyPath.c_str(),-1,nullptr,0,nullptr,nullptr);
    string legacy(length,0);
    WideCharToMultiByte(CP_ACP,0,legacyPath.c_str(),-1,legacy.data(),length,nullptr,nullptr);
    wstring roundTrip(legacyPath.size()+1,0);
    check(length && length-1+48 < MAX_PATH &&
          MultiByteToWideChar(CP_ACP,0,legacy.data(),-1,roundTrip.data(),int(roundTrip.size())) &&
          legacyPath == roundTrip.c_str(), "Use a shorter output path with characters supported by the game.");
    check(!fs::exists(out) || !fs::equivalent(source,out),"Choose a separate output folder.");
    if (fs::exists(out/"block130.exe"))
        check(hashOf(readFile(out/"block130.exe",311296))==patchedHash,
              "Output contains another game. Choose a different folder.");
    auto shim = resource(SHIM), renderer = resource(RENDERER);
    ostringstream manifest;
    manifest << "{\n  \"source_sha256\":\"" << originalHash << "\",\n  \"patched_sha256\":\"" << patchedHash
             << "\",\n  \"compat_sha256\":\"" << hashOf(shim)
             << "\",\n  \"renderer_sha256\":\"" << hashOf(renderer) << "\",\n  \"sound_packs\": {";
    wstring result = L"Patch complete.";
    fs::create_directories(out);
    // Stage before replacing files. Keep the previous version until every rename succeeds.
    fs::path stage = out / (L".patch-" + to_wstring(GetCurrentProcessId()));
    check(fs::create_directory(stage),"Cannot create working folder.");
    vector<fs::path> pending, installed, saved;
    try {
        auto put = [&](const fs::path& rel, const Bytes& bytes) {
            fs::create_directories((stage/rel).parent_path());
            writeFile(stage/rel,bytes);
            pending.push_back(rel);
        };
        put("block130.exe",exe);
        put("B130D.dll",shim);
        put("B130R.dll",renderer);
        put("ddraw.ini",resource(CONFIG));
        put("LICENSE.remaster.txt",resource(TERMS));
        put("LICENSE.cnc-ddraw.txt",resource(CNC));
        put("LICENSE.cnc-ddraw-notices.txt",resource(BUNDLED));
        for (auto name : {"block130.sys","block130.dat","block130-modern.ini"})
            if (!fs::exists(out/name) && fs::is_regular_file(source/name))
                put(name,readFile(source/name,1<<20));
        for (auto dir : {"wave","wave/custom","wave/original","wave/arcade"}) {
            fs::create_directories(out/dir);
            check(!(GetFileAttributesW((out/dir).c_str()) & FILE_ATTRIBUTE_REPARSE_POINT),
                  "Choose an output folder without linked sound directories.");
        }
        for (int i=0;i<2;++i) {
            string name = i ? "arcade" : "original";
            auto input = paths[i+2];
            Pack pack;
            if (!input.empty()) {
                try { pack = loadPack(input); }
                catch (const exception&) { result += i ? L" Arcade skipped." : L" Original skipped."; }
            }
            fs::path folder = fs::path("wave")/name;
            manifest << (i ? ",\n" : "\n") << "    \"" << name << "\":{";
            bool first = true;
            for (auto key : sounds) {
                auto rel = folder/key;
                auto entry = pack.find(key);
                if (entry!=pack.end()) put(rel,entry->second);
                else if (!fs::is_regular_file(out/rel)) continue;
                manifest << (first ? "" : ",") << "\"" << key << "\":\""
                         << hashOf(entry!=pack.end()?entry->second:readFile(out/rel,64u<<20)) << "\"";
                first = false;
            }
            manifest << "}";
        }
        manifest << "\n  }\n}\n";
        put("patch-manifest.json",manifest.str());
        for (auto& rel : pending) {
            if (fs::exists(out/rel)) {
                check(fs::is_regular_file(out/rel),"A folder blocks an output file.");
                fs::create_directories((stage/"backup"/rel).parent_path());
                fs::rename(out/rel, stage/"backup"/rel);
                saved.push_back(rel);
            }
            fs::rename(stage/rel,out/rel);
            installed.push_back(rel);
        }
    } catch (...) {
        for (auto& rel : installed) fs::rename(out/rel,stage/rel);
        for (auto& rel : saved) fs::rename(stage/"backup"/rel,out/rel);
        error_code ec;
        fs::remove_all(stage,ec);
        throw;
    }
    fs::remove_all(stage);
    return result;
}
