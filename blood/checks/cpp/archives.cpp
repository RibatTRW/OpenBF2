// Oracle for the archives check: the engine's own FileManager and ZipArchive answer every lookup.
// Which zip entry or disk file the engine opened is observed where it leaves those classes (ld --wrap
// on minizip and open), so FileManager's search order is not restated here.
//
//   archives-oracle list DATA OUT        every path the mounted game offers, with its number of holders
//   archives-oracle read DATA LIST OUT   for each "flag<TAB>path": what the engine opens; flag 1 reads it

#include <dirent.h>
#include <fcntl.h>
#include <openssl/sha.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <list>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "IO/File/FileManager.h"
#include "IO/File/ZipArchive.h"
#include "IO/File/UnixFileSystem.h"
#include "IO/Stream/MemStream.h"
#include "Core/ClassManager.h"
#include "Core/Ids.h"
#include "Core/LoadStat.h"
#include "Core/StringUtil.h"

using namespace dice::hfe;
using namespace dice::hfe::io;

namespace {

std::map<unzFile, std::string> g_handles;
std::string g_zip;
unsigned long g_crc = 0, g_zipSize = 0;
std::string g_loose;

alignas(LoadStat) char g_loadStat[sizeof(LoadStat)];

}

// The loading screen's progress counter; it takes no part in resolving or reading a file.
namespace dice { namespace hfe {
ClassManager* classManager = 0;
LoadStat* loadStat = reinterpret_cast<LoadStat*>(g_loadStat);
void LoadStat::incLoadCounter(int) {}
void LoadStat::setCurrentFile(const std::string&) {}
} }

extern "C" {
unzFile __real_unzOpen(const char*);
int __real_unzOpenCurrentFile(unzFile);
int __real_open(const char*, int, ...);

unzFile __wrap_unzOpen(const char* path)
{
    unzFile f = __real_unzOpen(path);
    if (f) g_handles[f] = path;
    return f;
}

int __wrap_unzOpenCurrentFile(unzFile f)
{
    unz_file_info info;
    if (unzGetCurrentFileInfo(f, &info, 0, 0, 0, 0, 0, 0) == UNZ_OK)
    {
        g_zip = g_handles[f];
        g_crc = info.crc;
        g_zipSize = info.uncompressed_size;
    }
    return __real_unzOpenCurrentFile(f);
}

int __wrap_open(const char* path, int flags, ...)
{
    va_list args;
    va_start(args, flags);
    const int mode = va_arg(args, int);
    va_end(args);
    const int fd = __real_open(path, flags, mode);
    if (fd >= 0) g_loose = path;
    return fd;
}
}

namespace {

struct Streams : IClassServer
{
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    void getClassList(std::vector<ClassRegInfo>& out) override
    {
        ClassRegInfo info = { CID_MemStream, "MemStream", &MemStream::create };
        out.push_back(info);
    }
    void getSingletonList(std::vector<SingletonRegInfo>&) override {}
};

struct Mounted { IArchive* archive; std::string at; };

FileManager* files;
std::vector<Mounted> mounted;

void die(const std::string& what)
{
    std::fprintf(stderr, "%s\n", what.c_str());
    std::exit(2);
}

IStream* openRead(const std::string& path)
{
    return files->open(path, IFileSystem::FILEMODE_READ, static_cast<IFileSystem::FileAccess>(0), 0);
}

bool drain(IStream* stream, std::vector<char>& out)
{
    const int size = stream->getAvailableBytes();
    if (size < 0) return false;
    out.resize(size);
    unsigned int at = 0;
    while (at < out.size())
    {
        const unsigned int got = stream->read(out.data() + at, out.size() - at);
        if (got == 0 || got > out.size() - at) break;
        at += got;
    }
    out.resize(at);
    return at == static_cast<unsigned int>(size);
}

void mount(const std::string& archive, const std::string& at)
{
    IArchive* a = files->mountArchive(archive, at, true);
    if (a)
        mounted.push_back(Mounted{ a, at });
    else
        std::fprintf(stderr, "not mounted: %s at %s\n", archive.c_str(), at.c_str());
}

// The engine runs these through its script console; this reads only the statements Project
// Reality's archive scripts use and stops on any other, so none is skipped unnoticed.
void runScript(const std::string& name)
{
    IStream* stream = openRead(name);
    if (!stream)
    {
        std::fprintf(stderr, "no script: %s\n", name.c_str());
        return;
    }
    std::vector<char> data;
    drain(stream, data);
    stream->release();

    std::map<std::string, std::string> vars;
    struct Branch { bool parent, taken, active; };
    std::vector<Branch> branches;
    std::istringstream lines(std::string(data.begin(), data.end()));
    for (std::string line; std::getline(lines, line);)
    {
        std::istringstream words(line);
        std::vector<std::string> t;
        for (std::string w; words >> w;)
        {
            if (w.size() >= 2 && w.front() == '"' && w.back() == '"') w = w.substr(1, w.size() - 2);
            t.push_back(w);
        }
        if (t.empty()) continue;
        const std::string head = getLowerCase(t[0]);
        const bool active = branches.empty() || branches.back().active;
        if (head == "rem") continue;
        if (head == "if" && t.size() == 4 && t[2] == "==")
        {
            const bool yes = std::atoi(vars[getLowerCase(t[1])].c_str()) == std::atoi(t[3].c_str());
            branches.push_back(Branch{ active, yes, active && yes });
        }
        else if (head == "else" && !branches.empty())
            branches.back().active = branches.back().parent && !branches.back().taken;
        else if (head == "endif" && !branches.empty())
            branches.pop_back();
        else if (!active || head == "var")
            continue;
        else if (head == "filemanager.fileexists" && t.size() == 4 && t[2] == "->")
            vars[getLowerCase(t[3])] = files->fileExists(t[1]) ? "1" : "0";
        else if (head == "filemanager.mountarchive" && t.size() >= 3)
            mount(t[1], t[2]);
        else
            die("unknown statement in " + name + ": " + line);
    }
}

// The order of BF2Engine's startup, then of GameLogic::load for the level.
void mountGame()
{
    ClassManager* classes = new ClassManager;
    static Streams streams;
    classes->registerServer(&streams);
    classManager = classes;

    files = new FileManager;
    files->setBaseSystem(new UnixFileSystem);
    files->addArchiveHandler(new ZipArchiveHandler);
    files->addPath("mods/bf2");
    files->addPath("mods/pr");

    files->permitMountArchives(true);
    runScript("ServerArchives.con");
    runScript("ClientArchives.con");
    files->permitMountArchives(false);

    const char* chosen = std::getenv("BF2_BLOOD_LEVEL");
    const std::string level = std::string("Levels/") + (chosen ? chosen : "gaza_2");
    files->permitMountArchives(true);
    mount(level + "/server.zip", level);
    runScript(level + "/ServerArchives.con");
    mount(level + "/client.zip", level);
    runScript(level + "/ClientArchives.con");
    files->permitMountArchives(false);
    std::fprintf(stderr, "mounts=%zu\n", mounted.size());
}

void walk(const std::string& root, const std::string& rel, std::map<std::string, int>& out)
{
    const std::string dir = rel.empty() ? root : root + "/" + rel;
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    while (const dirent* e = readdir(d))
    {
        const std::string leaf = e->d_name;
        if (leaf == "." || leaf == "..") continue;
        const std::string child = rel.empty() ? leaf : rel + "/" + leaf;
        struct stat st;
        if (stat((root + "/" + child).c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode))
            walk(root, child, out);
        else
            ++out[getLowerCase(child)];
    }
    closedir(d);
}

void list(const char* outPath)
{
    std::map<std::string, int> holders;
    for (const Mounted& m : mounted)
    {
        std::list<FileInfo> entries;
        m.archive->findFiles(m.at, true, entries);
        std::string prefix = getLowerCase(m.at);
        fixPath(prefix, '/');
        for (const FileInfo& f : entries)
            ++holders[prefix + f.name];
    }
    walk("mods/pr", "", holders);
    walk("mods/bf2", "", holders);
    std::ofstream out(outPath, std::ios::binary);
    for (const auto& h : holders)
        out << h.first << '\t' << h.second << '\n';
}

std::string sha(const std::vector<char>& data)
{
    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.data()), data.size(), digest);
    char text[2 * SHA256_DIGEST_LENGTH + 1];
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i)
        std::snprintf(text + 2 * i, 3, "%02x", digest[i]);
    return text;
}

void read(const char* listPath, const char* outPath)
{
    std::ifstream in(listPath, std::ios::binary);
    std::ofstream out(outPath, std::ios::binary);
    unsigned long long ns = 0, timed = 0, readFileDiffers = 0;
    for (std::string line; std::getline(in, line);)
    {
        const bool full = line[0] == '1';
        const std::string path = line.substr(2);
        g_zip.clear();
        g_loose.clear();
        std::vector<char> data;

        const auto start = std::chrono::steady_clock::now();
        IStream* stream = openRead(path);
        bool complete = true;
        if (stream && full) complete = drain(stream, data);
        const long long size = !stream ? 0 : full ? static_cast<long long>(data.size())
                                                  : stream->getAvailableBytes();
        if (stream) stream->release();
        const auto stop = std::chrono::steady_clock::now();
        const std::string source = g_zip.empty() ? "loose:" + g_loose : g_zip;
        char crc[16] = "-";
        if (!g_zip.empty()) std::snprintf(crc, sizeof crc, "%08lx", g_crc);
        if (full)
        {
            ns += std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
            ++timed;
        }

        out << path << '\t';
        if (!stream)
        {
            out << "MISSING\t0\t-\t-\n";
            continue;
        }
        std::string hash = !full ? "-" : complete ? sha(data) : "SHORT";
        if (full)
        {
            std::vector<char> again(data.size() + 1);
            unsigned int got = 0;
            if (!files->readFile(path, again.data(), data.size(), got) || got != data.size()
                || std::memcmp(again.data(), data.data(), data.size()) != 0)
            {
                hash += "+readFile-differs";
                ++readFileDiffers;
            }
        }
        out << source << '\t' << size << '\t' << crc << '\t' << hash << '\n';
    }
    std::printf("ns=%llu timed=%llu readfile_differs=%llu\n", ns, timed, readFileDiffers);
}

}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (!((mode == "list" && argc == 4) || (mode == "read" && argc == 5)))
        die("usage: list DATA OUT | read DATA LIST OUT");
    if (chdir(argv[2]) != 0) die(std::string("cannot enter ") + argv[2]);
    mountGame();
    if (mode == "list")
        list(argv[3]);
    else
        read(argv[3], argv[4]);
    return 0;
}
