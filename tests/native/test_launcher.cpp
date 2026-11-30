// Launcher core: JSON round trips, hosts redirect checks, session profiles, argument quoting.
#include <map>
#include <string>
#include <vector>

#include "pb_test.h"
#include "pbl/json.h"
#include "pbl/session.h"

using namespace pbl;

PB_TEST(launcher_json_parses_and_keeps_untouched_text) {
    const std::string text =
        "{\n  \"GPU\": {\n    \"window_width\": 1280,\n    \"rcas\": 0.250,\n    \"mode\": \"Windowed\"\n  },\n"
        "  \"list\": [1, true, null, \"a\\\"b\\u00e9\"]\n}";
    Json j;
    std::string err;
    PB_CHECK(Json::parse(text, j, err));
    PB_CHECK(j.find("GPU") && j.find("GPU")->find("window_width")->asInt() == 1280);
    PB_CHECK(j.find("GPU")->find("mode")->asString() == "Windowed");
    PB_CHECK(j.find("list")->items().size() == 4 && j.find("list")->items()[1].asBool());
    PB_CHECK(j.find("list")->items()[3].asString() == "a\"b\xC3\xA9");

    // Edit one value, add one section; everything else serializes as it was read.
    j["GPU"]["window_width"] = Json::number(1920);
    j["General"]["enable_upnp"] = Json::boolean(false);
    const std::string out = j.dump();
    PB_CHECK(out.find("\"window_width\": 1920") != std::string::npos);
    PB_CHECK(out.find("\"rcas\": 0.250") != std::string::npos);  // number text preserved
    PB_CHECK(out.find("\"enable_upnp\": false") != std::string::npos);
    Json again;
    PB_CHECK(Json::parse(out, again, err));
    PB_CHECK(again.dump() == out);
    PB_CHECK(again.members().front().first == "GPU" && again.members().back().first == "General");  // key order kept
}

PB_TEST(launcher_json_rejects_malformed_input) {
    Json j;
    std::string err;
    PB_CHECK(!Json::parse("{\"a\": }", j, err) && !err.empty());
    PB_CHECK(!Json::parse("{\"a\": 1,}", j, err));
    PB_CHECK(!Json::parse("[1, 2", j, err));
    PB_CHECK(!Json::parse("{} x", j, err));
    PB_CHECK(!Json::parse("\"open", j, err));
    PB_CHECK(Json::parse("\xEF\xBB\xBF{}", j, err) && j.isObject());  // BOM tolerated
}

PB_TEST(launcher_hosts_redirect_checks) {
    const std::string list = "# comment\n127.0.0.1   signon.example.net\n127.0.0.1\tcdn.example.net\r\n"
                             "10.0.0.1 other.example.net\n127.0.0.1   signon.example.net\n";
    const auto names = parseRedirectNames(list);
    PB_CHECK(names.size() == 2 && names[0] == "signon.example.net" && names[1] == "cdn.example.net");

    const std::string hosts = "# hosts\n127.0.0.1 localhost\n10.77.0.2   signon.example.net\n"
                              "127.0.0.1   cdn.example.net\n#10.77.0.2 cdn.example.net\n";
    const auto missing = missingRedirects(hosts, names, "10.77.0.2");
    PB_CHECK(missing.size() == 1 && missing[0] == "cdn.example.net");  // wrong target and a comment do not count
    PB_CHECK(missingRedirects(hosts + "10.77.0.2 CDN.example.net # note\n", names, "10.77.0.2").empty());
    // A line with two names is not the shape upstream writes, so it does not count.
    PB_CHECK(missingRedirects("10.77.0.2 a.example.net cdn.example.net\n", {"cdn.example.net"}, "10.77.0.2").size() == 1);
}

PB_TEST(launcher_env_profile_substitutes_and_validates) {
    const std::map<std::string, std::string> vars{{"OUT", "C:\\run 1"}, {"IP", "10.77.0.2"}};
    std::vector<std::pair<std::string, std::string>> env;
    std::string err;
    PB_CHECK(parseEnvProfile("# session\nD1_IP={IP}\n D1_UPLOAD_DIR = {OUT}\\uploads \nD1_EMPTY=\nD1_LIST=4,3\n", vars, env, err));
    PB_CHECK(env.size() == 4);
    PB_CHECK(env[0].first == "D1_IP" && env[0].second == "10.77.0.2");
    PB_CHECK(env[1].second == "C:\\run 1\\uploads");
    PB_CHECK(env[2].first == "D1_EMPTY" && env[2].second.empty());
    env.clear();
    PB_CHECK(!parseEnvProfile("D1_X={NOPE}\n", vars, env, err) && err.find("NOPE") != std::string::npos);
    PB_CHECK(!parseEnvProfile("no equals sign\n", vars, env, err) && err.find("line 1") != std::string::npos);
    PB_CHECK(!parseEnvProfile("BAD NAME=1\n", vars, env, err));
    PB_CHECK(!parseEnvProfile("D1_X={OUT\n", vars, env, err));
}

PB_TEST(launcher_argument_quoting_and_address_sets) {
    PB_CHECK(quoteArg("plain") == "plain");
    PB_CHECK(quoteArg("C:\\Platinum Banner\\tls.key") == "\"C:\\Platinum Banner\\tls.key\"");
    PB_CHECK(quoteArg("dir with space\\") == "\"dir with space\\\\\"");  // trailing backslash doubled
    PB_CHECK(quoteArg("say \"hi\"") == "\"say \\\"hi\\\"\"");
    PB_CHECK(quoteArg("") == "\"\"");
    PB_CHECK(sameAddressSet("0.0.0.0-10.76.255.255, 10.78.0.0-255.255.255.255,::-FFFF:ffff",
                            "::-ffff:ffff,10.78.0.0-255.255.255.255,0.0.0.0-10.76.255.255"));
    PB_CHECK(!sameAddressSet("0.0.0.0-10.76.255.255", "0.0.0.0-10.76.255.255,10.78.0.0-255.255.255.255"));
    PB_CHECK(!sameAddressSet("*", ""));
}

PB_TEST(launcher_last_lines_strip_colour_and_blanks) {
    PB_CHECK(lastLines("one\r\n\r\ntwo\n\x1b[31mthree\x1b[0m\n   \nfour", 2) == "three\nfour");
    PB_CHECK(lastLines("only", 5) == "only");
    PB_CHECK(lastLines("", 3).empty());
}
