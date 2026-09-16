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

static std::string parseJsonRpcId(const std::string& body) {
    auto isWs = [](char ch) { return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r'; };

    // Only the "id" of the top-level envelope identifies the request. Taking the first
    // "id" found anywhere also matches ids nested in the arguments — vcvrack_set_params
    // carries params:[{"id":..,"value":..}] — and echoing a nested id back strands the
    // client, which waits forever for a reply whose id it can never match.
    size_t valuePos = std::string::npos;
    int depth = 0;
    for (size_t i = 0; i < body.size(); i++) {
        char c = body[i];
        if (c == '{' || c == '[') { depth++; continue; }
        if (c == '}' || c == ']') { depth--; continue; }
        if (c != '"') continue;

        if (depth == 1 && body.compare(i, 4, "\"id\"") == 0) {
            size_t j = i + 4;
            while (j < body.size() && isWs(body[j])) j++;
            if (j < body.size() && body[j] == ':') { valuePos = j + 1; break; }
        }
        // Skip the string literal, so quoted text is never scanned as structure.
        for (i++; i < body.size(); i++) {
            if (body[i] == '\\') { i++; continue; }
            if (body[i] == '"') break;
        }
    }
    if (valuePos == std::string::npos) return "null";

    size_t pos = valuePos;
    while (pos < body.size() && isWs(body[pos])) pos++;
    if (pos >= body.size()) return "null";

    char c = body[pos];
    if (c == '"') {
        size_t end = pos + 1;
        while (end < body.size()) {
            if (body[end] == '\\') { end += 2; continue; }
            if (body[end] == '"') break;
            end++;
        }
        if (end >= body.size()) return "null";
        return body.substr(pos, end - pos + 1);
    }
    if (c == 'n') return "null";

    size_t end = pos;
    while (end < body.size() && body[end] != ',' && body[end] != '}' && !isWs(body[end])) end++;
    return body.substr(pos, end - pos);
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

void test_parseJsonRpcId() {
    printf("\nparseJsonRpcId()\n");

    // Simple envelopes, id first.
    CHECK("numeric id",
          parseJsonRpcId(R"({"jsonrpc":"2.0","id":1,"method":"ping"})") == "1");
    CHECK("string id",
          parseJsonRpcId(R"({"jsonrpc":"2.0","id":"abc","method":"ping"})") == "\"abc\"");
    CHECK("null id",
          parseJsonRpcId(R"({"jsonrpc":"2.0","id":null,"method":"ping"})") == "null");
    CHECK("missing id → null",
          parseJsonRpcId(R"({"jsonrpc":"2.0","method":"ping"})") == "null");

    // A tools/call whose *arguments* contain their own "id" keys. vcvrack_set_params
    // is the real case: params is an array of {"id":..,"value":..} objects. The
    // top-level id must win, whichever order the client serializes members in,
    // otherwise the server answers an id the client never asked about and the
    // client waits for a reply that never comes.
    std::string idLast =
        R"({"jsonrpc":"2.0","method":"tools/call","params":{"name":"vcvrack_set_params",)"
        R"("arguments":{"moduleId":123,"params":[{"id":3,"value":0.45}]}},"id":99999})";
    CHECK("nested param id does not shadow top-level id",
          parseJsonRpcId(idLast) == "99999");

    std::string idFirst =
        R"({"jsonrpc":"2.0","id":42,"method":"tools/call","params":{"name":"vcvrack_set_params",)"
        R"("arguments":{"moduleId":123,"params":[{"id":3,"value":0.45}]}}})";
    CHECK("top-level id read when it comes first",
          parseJsonRpcId(idFirst) == "42");

    // Whitespace / pretty-printed bodies.
    CHECK("pretty-printed id",
          parseJsonRpcId("{\n  \"method\": \"ping\",\n  \"id\": 7\n}") == "7");

    // An "id" appearing inside a string value must not be mistaken for the key.
    CHECK("id inside string value ignored",
          parseJsonRpcId(R"({"method":"say \"id\" loud","id":5})") == "5");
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

int main() {
    printf("JSON helper unit tests\n%s", std::string(50, '-').c_str());

    test_jsonStr();
    test_jsonKV();
    test_jsonKVs();
    test_ok_wrapper();
    test_err_wrapper();
    test_parseJsonString();
    test_parseJsonDouble();
    test_parseJsonRpcId();
    test_round_trip_ok();

    printf("\n%s\n", std::string(50, '-').c_str());
    printf("Results: %d passed, %d failed\n", pass_count, fail_count);
    return fail_count == 0 ? 0 : 1;
}
