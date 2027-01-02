// The files with settings: what is in them, what is said about mistakes, and how a value is changed. Doesn't need Blur.

#include "SettingsTree.hpp"

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

int g_failures = 0;

void check(bool isGood, std::string_view what)
{
    std::printf("%s  %.*s\n", isGood ? "ok  " : "FAIL", static_cast<int>(what.size()), what.data());
    g_failures += isGood ? 0 : 1;
}

void checkSame(const std::string& got, std::string_view wanted, std::string_view what)
{
    check(got == wanted, what);
    if (got != wanted)
        std::printf("      got: %s\n", got.c_str());
}

std::string mistakeIn(std::string_view json)
{
    try {
        settings::fromJson(json);
        return "";
    } catch (const std::exception& error) {
        return error.what();
    }
}

/// "views/last"
settings::Path pathOf(std::string_view text)
{
    settings::Path path;
    while (!text.empty())
        path.emplace_back(settings::takeUntil(text, '/'));
    return path;
}

void testReading()
{
    const settings::Node all = settings::fromJson("\xEF\xBB\xBF// first\n{\n  \"a\": 1.5, /* b */ \"High Beam\": [\"x\", \"y\"],\n  \"deep\": { \"is\": true, \"no\": null, \"text\": \"q\\\"\\u00e9\\n\" },\n}\n// end");
    checkSame(all.json(), "{\"a\": 1.5, \"High Beam\": [\"x\", \"y\"], \"deep\": {\"is\": true, \"no\": null, \"text\": \"q\\\"\xC3\xA9\\n\"}}", "comments and a comma at the end are nothing");
    check(all.find("high_beam") != nullptr && all.find("highBeam") == all.find("HIGH BEAM") && all.find("high") == nullptr, "a name counts by its letters");
    check(all.at(pathOf("deep/is")) != nullptr && all.at(pathOf("deep/is"))->line == 4, "everything knows its line");
    checkSame(settings::fromJson("{\"a\": {\"b\": [1, 2], \"c\": {}}}").json(0), "{\n    \"a\": {\n        \"b\": [1, 2],\n        \"c\": {}\n    }\n}", "it can be written so that people can read it");

    checkSame(mistakeIn("{\n\"a\": 1\n\"b\": 2 }"), "line 3: here a comma or } is missing", "a missing comma");
    checkSame(mistakeIn("{ \"a\": yes }"), "line 1: yes is no value. A text stands in quotation marks: \"yes\"", "a text without quotation marks");
    checkSame(mistakeIn("{ \"a\": \"b }\n"), "line 1: this text has no second quotation mark", "a text without an end");
    checkSame(mistakeIn("{ \"a\": \"lua\\roof.lua\" x"), "line 1: here a comma or } is missing", "a letter behind a \\ that means something");
    checkSame(mistakeIn("{ \"a\": \"lua\\doors.lua\" }"), "line 1: a \\ in a text is written twice: \\\\. In the name of a file, / does as well", "one that means nothing");
    checkSame(mistakeIn("{ a: 1 }"), "line 1: here the name of something should stand, in quotation marks, or }", "a name without quotation marks");
    checkSame(mistakeIn(std::string(100, '[')), "line 1: there are too many brackets in each other", "endless brackets");
    checkSame(mistakeIn("{} {}"), "line 1: there is something behind the end", "two at once");
    check(!mistakeIn("").empty() && !mistakeIn("[1, 2").empty() && !mistakeIn("/* {}").empty(), "a file that is cut off");
}

void testGroups()
{
    std::vector<std::string> said;
    const settings::Complain complain = [&said](const std::string& problem) { said.push_back(problem); };
    const settings::Node tree = settings::fromJson(R"({
        "size": 2, "big": 20, "is": "yes", "on": true, "place": [1, 2, 3], "names": "a, b", "more": ["c", "d"],
        "sizes": 3, "in": { "x": "1" }, "flat": 7, "does": [ { "x": 1 }, { "x": 2 } ], "way": [1, 2] })");
    settings::Group group(&tree, "", complain);
    float size = 1, big = 1, x = 0;
    bool is = false, isOn = false;
    std::vector<std::string> names, more;
    std::array<float, 3> place{}, way{};
    group.read("Size", size, 0, 10);
    group.read("big", big, 0, 10);
    group.read("is", is);
    group.read("on", isOn);
    group.read("names", names);
    group.read("more", more);
    group.readNumbers<3>("place", place, -10, 10, [](const std::array<float, 3>& numbers) { return numbers; });
    group.readNumbers<3>("way", way, -10, 10, [](const std::array<float, 3>& numbers) { return numbers; });
    settings::Group in = group.group("in");
    in.read("x", x, 0, 1);
    in.finish();
    settings::Group flat = group.group("flat");
    check(size == 2 && big == 1 && !is && isOn && x == 0 && place[2] == 3 && way[0] == 0, "values that make sense count, the others stay as they were");
    check(names == std::vector<std::string>{"a, b"} && more == std::vector<std::string>{"c", "d"}, "one text, or a list");
    check(group.list("does").size() == 2 && group.list("in").size() == 1 && group.list("nothing").empty(), "several groups, or one");
    check(!flat.isThere(), "a number is no group");
    group.finish();
    const std::vector<std::string> wanted{"line 2, big: it should be a number from 0 to 10, without quotation marks",
                                          "line 2, is: it should be true or false, without quotation marks",
                                          "line 3, way: it should be 3 numbers in [ ]",
                                          "line 3, in.x: it should be a number from 0 to 1, without quotation marks",
                                          "line 3, flat: it should be a group, in { }",
                                          "line 3, sizes: the plugin doesn't know that. Possible here: Size, big, is, on, names, more, place, way, in, flat, does, nothing"};
    check(said == wanted, "each mistake is told once, with its line");
    for (const std::string& line : said)
        if (said != wanted)
            std::printf("      got: %s\n", line.c_str());
}

void testChanging()
{
    const std::string text = "{\n    // the views\n    \"views\": { \"last\": \"far\", \"key\": \"C\" }, // behind\n    \"cars\": {}\n}\n";
    checkSame(settings::withValue(text, pathOf("views/last"), "\"close\""), "{\n    // the views\n    \"views\": { \"last\": \"close\", \"key\": \"C\" }, // behind\n    \"cars\": {}\n}\n",
              "one value is changed, and all else stays");
    checkSame(settings::withValue(text, pathOf("cars"), "{ \"7\": 1 }"), "{\n    // the views\n    \"views\": { \"last\": \"far\", \"key\": \"C\" }, // behind\n    \"cars\": { \"7\": 1 }\n}\n", "a whole group");
    checkSame(settings::withValue(text, pathOf("cars/7/far"), "2"), "{\n    // the views\n    \"views\": { \"last\": \"far\", \"key\": \"C\" }, // behind\n    \"cars\": {\n        \"7\": { \"far\": 2 }\n    }\n}\n",
              "one that is new");
    checkSame(settings::withValue(text, pathOf("free/speed"), "2"),
              "{\n    // the views\n    \"views\": { \"last\": \"far\", \"key\": \"C\" }, // behind\n    \"cars\": {},\n    \"free\": { \"speed\": 2 }\n}\n", "a new one in a new group");

    const std::string complete = "{\n    // what comes first\n    \"a\": 1, // one\n\n    // what comes then\n    \"b\": { \"c\": 2 }, // two\n\n    // and last\n    \"d\": 3\n}\n";
    checkSame(settings::withMissingGroups("{\r\n    \"b\": 5\r\n}\r\n", complete), "{\r\n    \"b\": 5,\r\n\r\n    // what comes first\r\n    \"a\": 1,\r\n\r\n\r\n    // and last\r\n    \"d\": 3\r\n}\r\n",
              "groups that an old file hasn't got come with their comments");
    checkSame(settings::withMissingGroups(complete, complete), complete, "nothing is missing");
    check(mistakeIn(settings::withMissingGroups("{}", complete)).empty(), "an empty one gets them all");
}

void testFiles()
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "Blur settings test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const std::filesystem::path json = folder / "Plugin.json";
    const std::string first = "{\n    // about the keys\n    \"keys\": { \"flash\": \"M\", \"all\": [\"A\", \"B\"] },\n    \"lan\": { \"send\": true, \"port\": 20105, \"places\": [0, 0] }\n}\n";
    std::string said;
    const settings::Complain complain = [&said](const std::string& problem) { said += problem + "\n"; };

    check(settings::create(json, first, complain) && settings::contentOf(json) == first, "the first start writes the file");
    settings::write(json, "{ \"lan\": {} }");
    check(settings::create(json, first, complain) && settings::contentOf(json)->find("about the keys") != std::string::npos, "an old one gets what it hasn't got");
    settings::write(json, "{ \"lan\": ");
    check(settings::create(json, first, complain) && settings::contentOf(json) == "{ \"lan\": " && !said.empty(), "one with a mistake stays as it is, and somebody is told");


    const auto contentIn = [&](const std::optional<std::string>& content) {
        const std::optional<settings::Node> node = settings::read(content, complain);
        return node ? node->json() : "nothing";
    };
    checkSame(contentIn("{ \"a\": 1 }"), "{\"a\": 1}", "what is in a file");
    checkSame(contentIn(std::nullopt), "null", "without a file there is nothing in it");
    checkSame(contentIn(" \n"), "null", "an empty one is the same");
    checkSame(contentIn("{"), "nothing", "one with a mistake can't be read");
    std::filesystem::remove_all(folder);
}

} // namespace

int main()
{
    testReading();
    testGroups();
    testChanging();
    testFiles();
    std::printf(g_failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
