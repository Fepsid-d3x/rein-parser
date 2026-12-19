#include "doctest.h"
#include "test_util.h"

#include <cstring>
#include <string>
#include <vector>

static std::string slurp(const std::string &p)
{
    std::string s;
    char b[512];
    FILE *f = fopen(p.c_str(), "r");
    while (f && fgets(b, sizeof(b), f))
        s += b;
    if (f)
        fclose(f);
    return s;
}

TEST_SUITE("escapes: parser")
{

    TEST_CASE("\\\" inside a quoted value does not end the string or start a comment")
    {
        loaded_config c("[A]\na = \"say \\\"hi\\\" # not a comment\" # real comment\n");
        CHECK(c.str("A", "a", "<missing>") == "say \"hi\" # not a comment");
    }

    TEST_CASE("\\n \\t \\r \\\\ are decoded inside quotes")
    {
        loaded_config c("[A]\nb = \"tab\\there\\nnl\\\\x\\r\"\n");
        CHECK(c.str("A", "b", "<missing>") == "tab\there\nnl\\x\r");
    }

    TEST_CASE("\\xHH hex escapes")
    {
        loaded_config c("[A]\nh1 = \"\\x41\\x62\\x1b[0m\"\nh2 = \"\\x00 \\xZZ \\x4 \\x4g\"\nh3 = "
                        "\"\\x52(not raw)\"\n");
        CHECK(c.str("A", "h1", "<missing>") == "Ab\x1b[0m");
        CHECK(c.str("A", "h2", "<missing>") ==
              "\\x00 \\xZZ \\x4 \\x4g"); // not valid escapes: kept as text //
        CHECK(c.str("A", "h3", "<missing>") == "R(not raw)");
    }

    TEST_CASE("unknown escapes keep their backslash")
    {
        loaded_config c("[A]\nc = \"C:\\dir\\file\"\n");
        CHECK(c.str("A", "c", "<missing>") == "C:\\dir\\file");
    }

    TEST_CASE("escaped backslash at the end of a quoted value is not a line continuation")
    {
        loaded_config c("[A]\nd = \"x\\\\\"\nafter = 1\n");
        CHECK(c.str("A", "d", "<missing>") == "x\\");
        CHECK(rein_get_int(c.cfg, "A", "after", 0) == 1);
    }

    TEST_CASE("legacy \"C:\\dir\\\" (unterminated by the new rules) is still read literally")
    {
        loaded_config c("[A]\ne = \"C:\\dir\\\"\nafter = 1\n");
        CHECK(c.str("A", "e", "<missing>") == "C:\\dir\\");
        CHECK(rein_get_int(c.cfg, "A", "after", 0) == 1);
    }

    TEST_CASE("unquoted values have no escapes")
    {
        loaded_config c("[A]\nf = a\\nb\n");
        CHECK(c.str("A", "f", "<missing>") == "a\\nb");
    }

    TEST_CASE("$$ is a literal dollar sign, also in front of a brace")
    {
        loaded_config c("@set X = 1\n[A]\ng = $${X} $X ${X} $$\nh = \"$${X}\"\nr = \"R($$x)R\"\n");
        CHECK(c.str("A", "g", "<missing>") == "${X} $X 1 $");
        CHECK(c.str("A", "h", "<missing>") == "${X}");
        CHECK(c.str("A", "r", "<missing>") == "$x");
    }

    TEST_CASE("quoted value continued over several lines")
    {
        loaded_config c("[A]\ni = \"a \\\n   b\\tc\"\n");
        CHECK(c.str("A", "i", "<missing>") == "a b\tc");
    }

    TEST_CASE("expanded variables are inserted verbatim and not unescaped again")
    {
        loaded_config c("@set P = \"C:\\\\new\"\n@set Q = \"a\\\"b\"\n[A]\nj = \"${P}\\n\"\nk = "
                        "${P}\nl = ${Q}\n");
        CHECK(c.str("A", "j", "<missing>") == "C:\\new\n");
        CHECK(c.str("A", "k", "<missing>") == "C:\\new");
        CHECK(c.str("A", "l", "<missing>") == "a\"b");
    }

    TEST_CASE("an escaped quote before '#' keeps the '#' inside the value")
    {
        loaded_config c("[A]\nm = \"a\\\"#b\" # c\n");
        CHECK(c.str("A", "m", "<missing>") == "a\"#b");
    }

    TEST_CASE("raw blocks have no backslash escapes")
    {
        loaded_config c("[A]\nn = \"R(a\\nb\\\"c)R\"\n");
        CHECK(c.str("A", "n", "<missing>") == "a\\nb\\\"c");
    }
}

TEST_SUITE("escapes: writer round trip")
{

    TEST_CASE("random tricky values survive save + parse unchanged")
    {
        const char alphabet[] = {'a',  'b',  'n',  't',    'R',    '(', ')', '{',  '}',
                                 '[',  ']',  ' ',  '\\',   '"',    '#', '=', '\n', '\t',
                                 '\r', '\v', '\f', '\x01', '\x1b', 'x', '4', '1'};
        const int na = (int)sizeof(alphabet);
        unsigned long long seed = 12345;
        auto next = [&]()
        {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            return (unsigned)(seed >> 33);
        };

        rein_fixture fx;
        std::string path = fx.path("fuzz.rein");
        int checked = 0;

        for (int round = 0; round < 60; ++round)
        {
            std::vector<std::string> values;
            rein_document_t *doc = rein_doc_create_new_config(path.c_str(), false);
            for (int k = 0; k < 50; ++k)
            {
                std::string v;
                int len = (int)(next() % 11);
                for (int i = 0; i < len; ++i)
                    v += alphabet[next() % na];
                values.push_back(v);
                rein_doc_add_value(doc, "S", ("k" + std::to_string(k)).c_str(), v.c_str(), "");
            }
            REQUIRE(rein_doc_save(doc));
            rein_doc_free(doc);

            rein_config_t *cfg = rein_alloc();
            REQUIRE(rein_parse(cfg, path.c_str(), false));
            for (int k = 0; k < 50; ++k)
            {
                std::string got =
                    rein_get(cfg, "S", ("k" + std::to_string(k)).c_str(), "<missing>");
                INFO("value #" << k << " of round " << round);
                CHECK(got == values[k]);
                ++checked;
            }
            rein_destroy(cfg);
        }
        CHECK(checked == 3000);
    }

    TEST_CASE("hand-picked values that look like syntax round-trip")
    {
        const std::vector<std::string> values = {"R(",
                                                 "R(x)R",
                                                 "R( # not a comment",
                                                 "R(a\nb)R\"",
                                                 "\"R(x)R\"",
                                                 ")R\"",
                                                 "\\",
                                                 "\\\\",
                                                 "\"",
                                                 "a\\",
                                                 "\\n",
                                                 "C:\\new\\table",
                                                 "x # y",
                                                 "k = v",
                                                 "  padded  ",
                                                 "\t",
                                                 "\x01\x1b[0m",
                                                 "\v",
                                                 "end\\\\",
                                                 "[Section]",
                                                 "@include \"x\"",
                                                 "@set A = 1",
                                                 "# comment-looking",
                                                 "line1\r\nline2",
                                                 "tail\n",
                                                 "\n"};
        rein_fixture fx;
        std::string path = fx.path("hand.rein");
        rein_document_t *doc = rein_doc_create_new_config(path.c_str(), false);
        for (size_t i = 0; i < values.size(); ++i)
            rein_doc_add_value(doc, "S", ("k" + std::to_string(i)).c_str(), values[i].c_str(), "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, path.c_str(), false));
        for (size_t i = 0; i < values.size(); ++i)
        {
            INFO("value #" << i);
            CHECK(std::string(rein_get(cfg, "S", ("k" + std::to_string(i)).c_str(), "<missing>")) ==
                  values[i]);
        }
        rein_destroy(cfg);
    }

    TEST_CASE("${...} stays live and $$ gives a literal dollar")
    {
        rein_fixture fx;
        std::string path = fx.path("g.rein");
        rein_document_t *doc = rein_doc_create_new_config(path.c_str(), false);
        rein_doc_add_global_var(doc, "VERSION", "1.0", "");
        rein_doc_add_value(doc, "S", "live", "v${VERSION}", "");
        rein_doc_add_value(doc, "S", "lit", "$${VERSION}", "");
        REQUIRE(rein_doc_save(doc));
        rein_doc_free(doc);

        std::string text = slurp(path);
        CHECK(text.find("live = v${VERSION}") != std::string::npos);
        CHECK(text.find("lit = $${VERSION}") != std::string::npos);

        rein_config_t *cfg = rein_alloc();
        REQUIRE(rein_parse(cfg, path.c_str(), false));
        CHECK(std::string(rein_get(cfg, "S", "live", "")) == "v1.0");
        CHECK(std::string(rein_get(cfg, "S", "lit", "")) == "${VERSION}");
        rein_destroy(cfg);
    }

    TEST_CASE("load + save of a file with escapes reads back the same values")
    {
        rein_fixture fx;
        std::string in = fx.write("in.rein",
                                  "@set X = 1\n"
                                  "[S]\n"
                                  "quote = \"a\\\"b # c\"\n"
                                  "path  = \"C:\\\\x\\\\y\"\n"
                                  "tab   = \"t\\tt\"\n"
                                  "nl    = \"l1\\nl2\"\n"
                                  "dollar = $${X}\n"
                                  "live  = ${X}\n"
                                  "plain = C:\\temp\\file\n"
                                  "unk   = \"C:\\dir\\file\"\n");
        std::string out = fx.path("out.rein");

        rein_document_t *doc = (rein_document_t *)calloc(1, sizeof(rein_document_t));
        REQUIRE(rein_doc_load(doc, in.c_str()));
        REQUIRE(rein_doc_save_as(doc, out.c_str()));
        rein_doc_free(doc);

        std::string text = slurp(out);
        CHECK(text.find("dollar = $${X}") != std::string::npos); // '$$' is not decoded by load //
        CHECK(text.find("live = ${X}") != std::string::npos);    // '${}' is not expanded by load //

        rein_config_t *a = rein_alloc(), *b = rein_alloc();
        REQUIRE(rein_parse(a, in.c_str(), false));
        REQUIRE(rein_parse(b, out.c_str(), false));
        const char *keys[] = {"quote", "path", "tab", "nl", "dollar", "live", "plain", "unk"};
        for (const char *k : keys)
        {
            INFO("key " << k);
            CHECK(std::string(rein_get(a, "S", k, "<missing>")) ==
                  std::string(rein_get(b, "S", k, "<missing2>")));
        }
        CHECK(std::string(rein_get(b, "S", "quote", "")) == "a\"b # c");
        CHECK(std::string(rein_get(b, "S", "path", "")) == "C:\\x\\y");
        CHECK(std::string(rein_get(b, "S", "dollar", "")) == "${X}");
        rein_destroy(a);
        rein_destroy(b);
    }
}
