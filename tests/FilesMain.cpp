// Tries the tree with the files that plugins, scripts and add-ons share, see tests/files.py. (With the code of Blur.exe, which unpacks single files.)

#include "AddOns.hpp"
#include "BlurImage.hpp"
#include "FileTree.hpp"
#include "Text.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int g_failed = 0;

void check(bool isRight, const std::string& what)
{
    std::printf("%s  %s\n", isRight ? "ok  " : "FAIL", what.c_str());
    g_failed += isRight ? 0 : 1;
}

void tryOut(const std::filesystem::path& folder)
{
    std::vector<addon::Candidate> candidates;
    for (const std::filesystem::path& place : addon::addOnsIn(folder / "addons")) {
        std::ifstream ini(place / "BlurAddOns.ini");
        std::string text((std::istreambuf_iterator<char>(ini)), std::istreambuf_iterator<char>());
        if (place.extension() == ".pak") // (which is what a single file has to say for itself)
            if (const addon::Mount pak("x", place); pak.find("bluraddons.ini")) {
                const std::vector<char> content = pak.read("bluraddons.ini");
                text.assign(content.begin(), content.end());
            }
        candidates.push_back({place.filename().string(), place, addon::iniValue(text, "Id")});
    }
    check(candidates.size() == 106, "106 add-ons");

    const auto start = std::chrono::steady_clock::now();
    const addon::FileTree tree(addon::mounted(candidates), {{"lua", folder / "mine"}});
    const auto made = std::chrono::steady_clock::now();
    const auto found = [&tree](const char* own, const char* kind, const char* name) { return tree.find(own, kind, name).value_or("nothing"); };
    const auto finds = [&](const char* own, const char* kind, const char* name, const std::string& place) {
        const std::string now = found(own, kind, name);
        check(now == place, std::string(own) + " looks for " + name + ": " + now + (now == place ? "" : " and not " + place));
    };
    const auto reads = [&tree](const char* place, const std::string& content) {
        const auto file = tree.read(place);
        const std::string now = file ? std::string(file->begin(), file->end()) : "nothing";
        check(now == content, std::string(place) + ": " + now);
    };

    // A name: the own one first, then the base. Never that of just any other add-on.
    finds("chiron", "lua", "roof.lua", "lua\\chiron\\roof.lua");
    finds("gtr", "lua", "roof.lua", "lua\\roof.lua");
    finds("", "lua", "roof.lua", "lua\\roof.lua");
    finds("gtr", "lua", "gtr_roof.lua", "lua\\gtr\\gtr_roof.lua");
    finds("", "lua", "gtr_roof.lua", "nothing");
    finds("gtr", "animations", "roof.cycle", "nothing");
    // A file that asks: what lies beside it comes first, then its add-on, then the base.
    finds("lua/chiron/lib/maths.lua", "lua", "helper.lua", "lua\\chiron\\lib\\helper.lua");
    finds("lua/chiron/roof.lua", "lua", "helper.lua", "lua\\chiron\\helper.lua");
    finds("chiron", "lua", "helper.lua", "lua\\chiron\\helper.lua");
    finds("lua/lib/maths.lua", "lua", "helper.lua", "lua\\lib\\helper.lua");
    finds("lua/chiron/lib/maths.lua", "lua", "roof.lua", "lua\\chiron\\roof.lua");
    finds("lua/chiron/lib/maths.lua", "lua", "lib/helper.lua", "lua\\chiron\\lib\\helper.lua");
    finds("lua/chiron/lib/maths.lua", "animations", "turn.cycle", "lua\\chiron\\lib\\turn.cycle");
    finds("lua/chiron/lib/maths.lua", "animations", "roof.cycle", "animations\\chiron\\roof.cycle");
    finds("LUA\\Chiron\\lib\\MATHS.lua", "animations", "animations/roof.cycle", "animations\\chiron\\roof.cycle");
    finds("addons/chiron/loose.lua", "", "chiron.bin", "addons\\chiron\\chiron.bin");
    finds("addons/chiron/loose.lua", "", "animations/roof.cycle", "animations\\chiron\\roof.cycle");
    finds("lua/gtr/gtr_roof.lua", "lua", "roof.lua", "lua\\roof.lua");
    finds("lua/gtr/gtr_roof.lua", "animations", "nissan.cycle", "animations\\gtr\\nissan.cycle");
    finds("lua/chiron/lib/maths.lua", "lua", "/roof.lua", "lua\\roof.lua");
    finds("lua/chiron/lib/maths.lua", "lua", "/helper.lua", "nothing");
    finds("lua/chiron/no such script.lua", "lua", "roof.lua", "lua\\roof.lua");
    // The one of a certain add-on, with and without the kind, in any capitals, with either slash.
    finds("gtr", "lua", "chiron/roof.lua", "lua\\chiron\\roof.lua");
    finds("gtr", "lua", "lua/Chiron/ROOF.lua", "lua\\chiron\\ROOF.lua");
    // A path from the folder of the own add-on, and from the top of the tree
    finds("chiron", "lua", "lua\\roof.lua", "lua\\chiron\\roof.lua");
    finds("chiron", "animations", "animations/roof.cycle", "animations\\chiron\\roof.cycle");
    finds("chiron", "animations", "animations/doors/left.cycle", "animations\\chiron\\doors\\left.cycle");
    finds("gtr", "lua", "lua/roof.lua", "lua\\roof.lua");
    finds("chiron", "lua", "/lua/roof.lua", "lua\\roof.lua");
    finds("chiron", "lua", "/roof.lua", "lua\\roof.lua");
    finds("chiron", "animations", "/animations/roof.cycle", "nothing");
    finds("chiron", "animations", "/chiron/roof.cycle", "animations\\chiron\\roof.cycle");
    finds("", "lua", "lua/roof.lua", "lua\\roof.lua");
    finds("gtr", "animations", "animations/chiron/roof.cycle", "animations\\chiron\\roof.cycle");
    finds("", "lua", "/lua/gtr/gtr_roof.lua", "lua\\gtr\\gtr_roof.lua");
    // Folders in folders
    finds("chiron", "lua", "lib/maths.lua", "lua\\chiron\\lib\\maths.lua");
    finds("gtr", "lua", "lib/maths.lua", "lua\\lib\\maths.lua");
    finds("gtr", "animations", "chiron/doors/left.cycle", "animations\\chiron\\doors\\left.cycle");
    finds("chiron", "audio", "door pack/metal/open.wav", "audio\\door pack\\metal\\open.wav");
    finds("", "animations", "many 001/a/b/c.cycle", "animations\\many 001\\a\\b\\c.cycle");
    finds("", "animations", "many 002/a/b/c.cycle", "animations\\many 002\\a\\b\\c.cycle");
    // Any other file, also without "addons" in front, and as it is in the add-on. However one asks for it, it has one place.
    finds("", "", "chiron/chiron.bin", "addons\\chiron\\chiron.bin");
    finds("", "", "addons/CHIRON/chiron.bin", "addons\\chiron\\chiron.bin");
    finds("chiron", "", "chiron.bin", "addons\\chiron\\chiron.bin");
    finds("gtr", "", "chiron.bin", "nothing");
    finds("", "", "door pack/about.txt", "addons\\door pack\\about.txt");
    finds("", "", "single/single.bin", "addons\\single\\single.bin");
    finds("", "", "chiron/addons/x.txt", "addons\\chiron\\addons\\x.txt");
    finds("", "", "chiron/lua/roof.lua", "lua\\chiron\\roof.lua");
    finds("gtr", "lua", "addons/chiron/lua/roof.lua", "lua\\chiron\\roof.lua");
    finds("gtr", "", "animations/chiron/roof.cycle", "animations\\chiron\\roof.cycle");
    finds("chiron", "", "lua/roof.lua", "lua\\chiron\\roof.lua"); // (the own one comes first)
    finds("chiron", "", "/lua/roof.lua", "lua\\roof.lua");
    finds("chiron", "", "/chiron.bin", "nothing");
    finds("chiron", "", "animations/roof.cycle", "animations\\chiron\\roof.cycle");
    // One that lies beside the other files of its add-on, and not in the folder of its kind.
    finds("chiron", "lua", "loose.lua", "addons\\chiron\\loose.lua");
    finds("gtr", "lua", "chiron/loose.lua", "addons\\chiron\\loose.lua");
    finds("gtr", "lua", "lua/chiron/loose.lua", "nothing");
    // Its folder's or file's name finds an add-on that has another one in the tree, too.
    finds("", "lua", "Nissan GT-R (R35)/gtr_roof.lua", "lua\\gtr\\gtr_roof.lua");
    finds("", "lua", "Nissan GT-R (R35).pak/gtr_roof.lua", "lua\\gtr\\gtr_roof.lua");
    // Two that want the same name, and one that can't have what it wants.
    finds("", "lua", "second gtr/roof.lua", "lua\\second gtr\\roof.lua");
    finds("", "lua", "strange/roof.lua", "lua\\strange\\roof.lua");
    // An add-on comes before a folder of the same name in the base, and what only the base has is found all the same.
    reads("lua\\chiron\\roof.lua", "chiron roof");
    reads("lua\\chiron\\mine.lua", "my own in there");
    // Out of the tree nobody gets.
    for (const char* kind : {"lua", ""})
        for (const char* name : {"../secret.txt", "chiron/../../secret.txt", "addons/../secret.txt", "secret.txt", "C:/Windows/win.ini", "", "/", "lua", "addons",
                                 "chiron", "addons/chiron", "..", "chiron//roof.lua", "chiron/chiron.bin.", "chiron/lua./roof.lua"})
            finds("chiron", kind, name, "nothing");
    for (const char* kind : {"..", "../..", "lua/..", "lua/../..", "C:", "/", "lua//x"})
        finds("chiron", kind, "secret.txt", "nothing");
    finds("chiron", "lua/", "roof.lua", "lua\\chiron\\roof.lua");
    finds("", "/animations", "chiron/roof.cycle", "animations\\chiron\\roof.cycle");
    // What is switched off
    finds("chiron", "lua", "_old.lua", "nothing");
    finds("", "lua", "chiron/_attic/x.lua", "nothing");
    finds("", "", "chiron/_draft.txt", "nothing");
    finds("", "lua", "_doors.lua", "lua\\_doors.lua"); // (the player's own: whoever asks for it by name gets it)

    reads("lua/roof.lua", "my roof");
    reads("LUA\\GTR\\gtr_roof.lua", "gtr");
    reads("audio/door pack/metal/open.wav", "metal");
    reads("animations/many 098/a/b/c.cycle", "98");
    reads("lua/none.lua", "nothing");
    reads("addons/chiron/chiron.bin", "chiron model");
    reads("chiron/chiron.bin", "chiron model");
    reads("door pack/about.txt", "doors for all");
    reads("single/single.bin", "one file");
    check(tree.size("lua/roof.lua") == 7 && tree.size("addons/door pack/about.txt") == 13 && tree.size("chiron/chiron.bin") == 12 && !tree.size("chiron/none"), "how long files are");

    const std::vector<std::string> scripts = tree.list("lua"), clips = tree.list("animations/chiron"), whole = tree.list("addons/chiron");
    check(whole.size() == 10 && whole.front() == "addons\\chiron\\addons\\x.txt" && std::ranges::find(whole, "addons\\chiron\\lua\\lib\\maths.lua") != whole.end(),
          "all files of one add-on: " + std::to_string(whole.size()));
    check(tree.list("chiron") == whole && tree.list("addons/chiron/lua").size() == 5 && tree.list("chiron/lua").size() == 5, "also without \"addons\" in front, and one folder of it");
    check(tree.list("addons").size() == 10 + 3 + 3 + 2 + 2 + 1 + 200, "all files of all add-ons: " + std::to_string(tree.list("addons").size()));
    check(tree.list("").size() == tree.list("addons").size() + 4, "everything there is: " + std::to_string(tree.list("").size()));
    check(scripts.size() == 112, "the list of all scripts has " + std::to_string(scripts.size()));
    check(!scripts.empty() && scripts.front() == "lua\\chiron\\mine.lua", "the base comes first");
    check(std::ranges::find(scripts, "lua\\gtr\\gtr_roof.lua") != scripts.end(), "that of a single file is in it");
    check(std::ranges::none_of(scripts, [](const std::string& place) { return place.find("\\_") != std::string::npos; }), "nothing that is switched off");
    check(clips == std::vector<std::string>{"animations\\chiron\\doors\\left.cycle", "animations\\chiron\\roof.cycle"}, "the clips of one add-on");
    check(tree.list("audio").size() == 2 && tree.list("nonsense").empty() && tree.list("../mine").empty(), "other lists");
    check(tree.nameOf(folder / "addons" / "Nissan GT-R (R35).pak") == "gtr", "what an add-on is called");

    check(tree.ownerOf("lua/chiron/roof.lua") == "chiron" && tree.ownerOf("lua/chiron/mine.lua") == "" && !tree.ownerOf("lua/none.lua"), "whose a file is");

    // A new file in a folder is there at once.
    std::ofstream(folder / "addons" / "chiron" / "lua" / "fresh.lua") << "fresh";
    reads("lua/chiron/fresh.lua", "fresh");
    // Folders of other plugins, also deeper ones.
    const addon::FileTree other(addon::mounted(candidates), {{"lua", folder / "mine"}, {"lua\\tool", folder / "mine" / "lib"}, {"things", folder / "mine"}});
    check(other.find("", "lua", "tool/maths.lua") == "lua\\tool\\maths.lua" && other.find("", "things", "roof.lua") == "things\\roof.lua", "folders of other plugins");
    check(std::ranges::count(other.list("lua/tool"), "lua\\tool\\maths.lua") == 1, "their lists");
    check(addon::isTreeFolder("lua\\my plugin") && !addon::isTreeFolder("..\\x") && !addon::isTreeFolder("") && !addon::isTreeFolder("C:\\x") && !addon::isTreeFolder("addons\\x"),
          "where a folder can go");

    const auto milliseconds = [](auto from, auto to) { return std::chrono::duration<double, std::milli>(to - from).count(); };
    const auto before = std::chrono::steady_clock::now();
    for (int i = 0; i < 1000; ++i)
        static_cast<void>(tree.find("chiron", "lua", "many 098/part.lua"));
    const auto after = std::chrono::steady_clock::now();
    static_cast<void>(tree.list("lua"));
    std::printf("      106 add-ons are in the tree after %.1f ms, a file is found in %.4f ms, a list of all takes %.1f ms\n", milliseconds(start, made),
                milliseconds(before, after) / 1000, milliseconds(after, std::chrono::steady_clock::now()));
}

} // namespace

int main(int count, char** arguments)
{
    if (count != 3) {
        std::puts("blur_files <Blur.exe> <folder from files.py>");
        return 2;
    }
    try {
        if (int exitCode = 0; rig::ranInFreshProcess(exitCode))
            return exitCode;
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        rig::mapBlur(arguments[1]);
        rig::resolveImports();
        rig::runAllInitialisers();
        rig::reportCrashes();
        tryOut(arguments[2]);
    } catch (const std::exception& error) {
        check(false, error.what());
    }
    std::printf("\n%s: %d failed\n", g_failed == 0 ? "PASSED" : "FAILED", g_failed);
    TerminateProcess(GetCurrentProcess(), g_failed == 0 ? 0 : 1); // the game's code has no orderly end here
}
