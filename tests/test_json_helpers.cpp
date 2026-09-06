/*
 * test_json_helpers.cpp
 *
 * Unit tests for the JSON builder/parser helpers used in src/RackMcpServer.cpp.
 * Compiled standalone — no VCV Rack SDK required.
 *
 * Build & run:
 *   c++ -std=c++17 -o tests/test_json_helpers tests/test_json_helpers.cpp && tests/test_json_helpers
 */

#include <cassert>
#include <cstdio>
#include <string>

// ─── Copy of helpers under test (keep in sync with src/RackMcpServer.cpp) ───

static std::string jsonStr(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += c;      break;
        }
    }
    return out + "\"";
}

static std::string jsonKV(const std::string& k, const std::string& v, bool last = false) {
    return jsonStr(k) + ": " + v + (last ? "" : ", ");
}

static std::string jsonKVs(const std::string& k, const std::string& s, bool last = false) {
    return jsonStr(k) + ": " + jsonStr(s) + (last ? "" : ", ");
}

static std::string ok(const std::string& body) {
    return "{" + jsonKVs("status", "ok") + jsonKV("data", body, true) + "}";
}

static std::string err(const std::string& msg) {
    return "{" + jsonKVs("status", "error") + jsonKVs("message", msg, true) + "}";
}

static std::string parseJsonString(const std::string& json, const std::string& key) {
    std::string searchKey = "\"" + key + "\"";
    auto pos = json.find(searchKey);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + searchKey.size());
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    auto end = json.find('"', pos + 1);
    if (end == std::string::npos) return "";
    return json.substr(pos + 1, end - pos - 1);
}

static double parseJsonDouble(const std::string& json, const std::string& key, double def = 0.0) {
    std::string searchKey = "\"" + key + "\"";
    auto pos = json.find(searchKey);
    if (pos == std::string::npos) return def;
    pos = json.find(':', pos + searchKey.size());
    if (pos == std::string::npos) return def;
    while (pos < json.size() && (json[pos] == ':' || json[pos] == ' ')) pos++;
    try { return std::stod(json.substr(pos)); }
    catch (...) { return def; }
}

// ─── Minimal test framework ──────────────────────────────────────────────────

static int pass_count = 0;
static int fail_count = 0;

#define CHECK(name, expr) do { \
    if (expr) { \
        printf("  [PASS] %s\n", name); \
        pass_count++; \
    } else { \
        printf("  [FAIL] %s\n", name); \
        fail_count++; \
    } \
} while(0)

/** The JSON-RPC id: the "id" member of the *top-level* object, and only that.
 *
 * This used to be `body.find("\"id\"")`, which takes whichever "id" comes first
 * in byte order anywhere in the request. JSON members are unordered, and a
 * tools/call body very often carries an "id" of its own inside `arguments`:
 * vcvrack_set_params passes params:[{"id":N,"value":V}], and delete_module and
 * delete_cable take {"id":N}. A client that serialises the envelope with "id"
 * after "params" -- Claude Code does -- therefore got that *argument's* id
 * echoed back as the response id.
 *
 * The failure is nasty because the call still works. The request is parsed and
 * applied, the reply is sent, and only the id on it is wrong; the client cannot
 * match the reply to any request it is waiting for, logs "a response for an
 * unknown message ID", discards it, and waits for ever. The tool call hangs
 * with no error while its side effect has already happened -- knobs move,
 * modules disappear -- so it reads as a permissions or transport problem rather
 * than a parsing one. Exactly the three tools whose arguments contain a bare
 * "id" were affected, and nothing else.
 *
 * So walk the body, tracking nesting depth and string state, and accept "id"
 * only as a key of the root object.
 */
static std::string parseJsonRpcId(const std::string& body) {
    auto isWs = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    const size_t n = body.size();
    size_t i = 0;
    int depth = 0;

    while (i < n) {
        const char c = body[i];

        // Strings are skipped wholesale so that braces, brackets or the text
        // "id" appearing inside one can never be mistaken for structure.
        if (c == '"') {
            size_t end = i + 1;
            while (end < n) {
                if (body[end] == '\\') { end += 2; continue; }
                if (body[end] == '"') break;
                end++;
            }
            if (end >= n) break;

            size_t after = end + 1;
            while (after < n && isWs(body[after])) after++;
            const bool isKey = (after < n && body[after] == ':');

            if (depth == 1 && isKey && body.compare(i, end - i + 1, "\"id\"") == 0) {
                size_t v = after + 1;
                while (v < n && isWs(body[v])) v++;
                if (v >= n) return "null";
                if (body[v] == '"') {
                    size_t e = v + 1;
                    while (e < n) {
                        if (body[e] == '\\') { e += 2; continue; }
                        if (body[e] == '"') break;
                        e++;
                    }
                    return body.substr(v, (e < n ? e : n - 1) - v + 1);
                }
                if (body[v] == 'n') return "null";
                size_t e = v;
                while (e < n && body[e] != ',' && body[e] != '}' && !isWs(body[e])) e++;
                return body.substr(v, e - v);
            }

            i = end + 1;
            continue;
        }

        if (c == '{' || c == '[') depth++;
        else if (c == '}' || c == ']') depth--;
        i++;
    }
    return "null";
}

// ─── Tests ───────────────────────────────────────────────────────────────────

void test_jsonStr() {
    printf("\njsonStr()\n");
    CHECK("plain string",         jsonStr("hello") == "\"hello\"");
    CHECK("empty string",         jsonStr("") == "\"\"");
    CHECK("escapes double-quote", jsonStr("a\"b") == "\"a\\\"b\"");
    CHECK("escapes backslash",    jsonStr("a\\b") == "\"a\\\\b\"");
    CHECK("escapes newline",      jsonStr("a\nb") == "\"a\\nb\"");
    CHECK("escapes tab",          jsonStr("a\tb") == "\"a\\tb\"");
    CHECK("unicode passthrough",  jsonStr("caf\xc3\xa9") == "\"caf\xc3\xa9\"");
}

void test_jsonKV() {
    printf("\njsonKV()\n");
    CHECK("non-last adds comma",  jsonKV("k", "v") == "\"k\": v, ");
    CHECK("last omits comma",     jsonKV("k", "v", true) == "\"k\": v");
    CHECK("numeric value",        jsonKV("n", "42", true) == "\"n\": 42");
}

void test_jsonKVs() {
    printf("\njsonKVs()\n");
    CHECK("string value quoted",  jsonKVs("k", "hello", true) == "\"k\": \"hello\"");
    CHECK("non-last has comma",   jsonKVs("k", "v") == "\"k\": \"v\", ");
}

void test_ok_wrapper() {
    printf("\nok()\n");
    std::string result = ok("{\"x\":1}");
    CHECK("starts with {",        result.front() == '{');
    CHECK("ends with }",          result.back() == '}');
    CHECK("contains status ok",   result.find("\"status\": \"ok\"") != std::string::npos);
    CHECK("contains data",        result.find("\"data\"") != std::string::npos);
    CHECK("data value present",   result.find("{\"x\":1}") != std::string::npos);
}

void test_err_wrapper() {
    printf("\nerr()\n");
    std::string result = err("something went wrong");
    CHECK("contains status error",  result.find("\"status\": \"error\"") != std::string::npos);
    CHECK("contains message key",   result.find("\"message\"") != std::string::npos);
    CHECK("contains message value", result.find("something went wrong") != std::string::npos);
}

void test_parseJsonString() {
    printf("\nparseJsonString()\n");
    std::string j = R"({"plugin": "VCV", "slug": "VCO-1", "name": "my name"})";
    CHECK("reads plugin",        parseJsonString(j, "plugin") == "VCV");
    CHECK("reads slug",          parseJsonString(j, "slug") == "VCO-1");
    CHECK("reads name",          parseJsonString(j, "name") == "my name");
    CHECK("missing key → empty", parseJsonString(j, "nope") == "");
    CHECK("empty json → empty",  parseJsonString("", "plugin") == "");

    // Embedded spaces in value
    std::string j2 = R"({"path": "/home/user/my patch.vcv"})";
    CHECK("path with space",     parseJsonString(j2, "path") == "/home/user/my patch.vcv");
}

void test_parseJsonDouble() {
    printf("\nparseJsonDouble()\n");
    std::string j = R"({"id": 3, "value": 0.75, "neg": -1.5, "zero": 0})";
    CHECK("integer",             parseJsonDouble(j, "id") == 3.0);
    CHECK("float",               parseJsonDouble(j, "value") == 0.75);
    CHECK("negative",            parseJsonDouble(j, "neg") == -1.5);
    CHECK("zero",                parseJsonDouble(j, "zero") == 0.0);
    CHECK("missing → default",   parseJsonDouble(j, "nope", 99.0) == 99.0);
    CHECK("empty → default",     parseJsonDouble("", "x", -1.0) == -1.0);
}

void test_round_trip_ok() {
    printf("\nRound-trip: ok() response parsing\n");
    // Build a typical /status response body and verify it round-trips through
    // our helpers correctly (simulates what the server sends and the client reads).
    std::string body = "{";
    body += jsonKVs("server", "VCV Rack MCP Bridge");
    body += jsonKVs("version", "1.0.0");
    body += jsonKV("sampleRate", "44100");
    body += jsonKV("moduleCount", "3", true);
    body += "}";
    std::string resp = ok(body);

    CHECK("status == ok",         parseJsonString(resp, "status") == "ok");
    // The body is nested — we can't directly parse the inner fields through
    // the simple parser, but we can check the string is present.
    CHECK("body embedded in resp", resp.find("VCV Rack MCP Bridge") != std::string::npos);
    CHECK("sampleRate present",    resp.find("44100") != std::string::npos);
}

// ─── Entry point ─────────────────────────────────────────────────────────────

void test_parseJsonRpcId() {
    printf("\nparseJsonRpcId()\n");

    // JSON members are unordered. A tools/call whose *arguments* carry an "id"
    // of their own must still echo the envelope's id, whichever order the
    // client serialised them in.
    std::string idFirst = R"({"jsonrpc":"2.0","id":555,"method":"tools/call","params":{"name":"vcvrack_set_params","arguments":{"moduleId":7,"params":[{"id":3,"value":1}]}}})";
    std::string idLast  = R"({"method":"tools/call","params":{"name":"vcvrack_set_params","arguments":{"moduleId":7,"params":[{"id":3,"value":1}]}},"jsonrpc":"2.0","id":555})";
    CHECK("envelope id, id before params", parseJsonRpcId(idFirst) == "555");
    CHECK("envelope id, id after params",  parseJsonRpcId(idLast)  == "555");

    // delete_module / delete_cable take a bare {"id":N} as their argument.
    std::string del = R"({"method":"tools/call","params":{"name":"vcvrack_delete_module","arguments":{"id":99}},"jsonrpc":"2.0","id":777})";
    CHECK("nested bare argument id",       parseJsonRpcId(del) == "777");

    CHECK("string id",   parseJsonRpcId(R"({"method":"x","params":{"arguments":{"id":3}},"id":"abc-1"})") == "\"abc-1\"");
    CHECK("null id",     parseJsonRpcId(R"({"method":"ping","id":null})") == "null");
    CHECK("absent id",   parseJsonRpcId(R"({"method":"notifications/initialized"})") == "null");
    CHECK("id inside a string value",
                         parseJsonRpcId(R"({"method":"x","params":{"note":"the \"id\" field"},"id":42})") == "42");
    CHECK("whitespace around colon",
                         parseJsonRpcId("{\"method\":\"x\", \"id\" : 8 }") == "8");
}

int main() {
    printf("JSON helper unit tests\n%s", std::string(50, '-').c_str());

    test_jsonStr();
    test_jsonKV();
    test_jsonKVs();
    test_ok_wrapper();
    test_err_wrapper();
    test_parseJsonString();
    test_parseJsonDouble();
    test_round_trip_ok();
    test_parseJsonRpcId();

    printf("\n%s\n", std::string(50, '-').c_str());
    printf("Results: %d passed, %d failed\n", pass_count, fail_count);
    return fail_count == 0 ? 0 : 1;
}
