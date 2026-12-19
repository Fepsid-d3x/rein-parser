#include "doctest.h"
#include "test_util.h"

#include <vector>

static std::vector<std::string> to_vec(char **arr)
{
    std::vector<std::string> v;
    for (int i = 0; arr && arr[i]; ++i)
        v.push_back(arr[i]);
    return v;
}

using strings = std::vector<std::string>;

TEST_SUITE("arrays")
{
    TEST_CASE("rein_get_array splits on the delimiter and trims every item")
    {
        loaded_config c("[App]\ntags = alpha ;  beta;gamma  \n");

        int n = -1;
        char **arr = rein_get_array(c.cfg, "App", "tags", ';', &n);

        REQUIRE(arr != nullptr);
        CHECK(n == 3);
        CHECK(to_vec(arr) == strings{"alpha", "beta", "gamma"});
        CHECK(arr[3] == nullptr);
        rein_array_free(arr);
    }

    TEST_CASE("rein_get_array works with any delimiter character")
    {
        loaded_config c("[A]\ncsv = a,b,c\npipes = x|y\nmixed = a;b,c\n");

        int n = 0;
        char **arr = rein_get_array(c.cfg, "A", "csv", ',', &n);
        CHECK(n == 3);
        CHECK(to_vec(arr) == strings{"a", "b", "c"});
        rein_array_free(arr);

        arr = rein_get_array(c.cfg, "A", "pipes", '|', &n);
        CHECK(n == 2);
        CHECK(to_vec(arr) == strings{"x", "y"});
        rein_array_free(arr);

        arr = rein_get_array(c.cfg, "A", "mixed", ',', &n);
        CHECK(n == 2);
        CHECK(to_vec(arr) == strings{"a;b", "c"});
        rein_array_free(arr);
    }

    TEST_CASE("rein_get_array drops empty items and keeps inner spaces")
    {
        loaded_config c("[A]\nv = one;; two words ; ;three;\n");

        int n = 0;
        char **arr = rein_get_array(c.cfg, "A", "v", ';', &n);

        CHECK(n == 3);
        CHECK(to_vec(arr) == strings{"one", "two words", "three"});
        rein_array_free(arr);
    }

    TEST_CASE("a single value is a one-element array")
    {
        loaded_config c("[Server]\nport = 9000\n");

        int n = 0;
        char **arr = rein_get_array(c.cfg, "Server", "port", ';', &n);

        REQUIRE(arr != nullptr);
        CHECK(n == 1);
        CHECK(std::string(arr[0]) == "9000");
        CHECK(arr[1] == nullptr);
        rein_array_free(arr);
    }

    TEST_CASE("rein_get_array returns NULL for missing, empty and delimiter-only values")
    {
        loaded_config c("[A]\nempty =\nonly_delims = ; ; ;\n");

        int n = 99;
        CHECK(rein_get_array(c.cfg, "A", "empty", ';', &n) == nullptr);
        CHECK(n == 0);

        n = 99;
        CHECK(rein_get_array(c.cfg, "A", "only_delims", ';', &n) == nullptr);
        CHECK(n == 0);

        n = 99;
        CHECK(rein_get_array(c.cfg, "A", "missing", ';', &n) == nullptr);
        CHECK(n == 0);

        n = 99;
        CHECK(rein_get_array(c.cfg, "Missing", "x", ';', &n) == nullptr);
        CHECK(n == 0);
    }

    TEST_CASE("out_count may be NULL and rein_array_free accepts NULL")
    {
        loaded_config c("[A]\nv = 1;2\n");

        char **arr = rein_get_array(c.cfg, "A", "v", ';', nullptr);
        REQUIRE(arr != nullptr);
        CHECK(to_vec(arr) == strings{"1", "2"});
        rein_array_free(arr);
        rein_array_free(nullptr);
    }

    TEST_CASE("a quoted value is split as a whole")
    {
        loaded_config c("[A]\nq = \"a; b; c\"\n");

        int n = 0;
        char **arr = rein_get_array(c.cfg, "A", "q", ';', &n);
        CHECK(n == 3);
        CHECK(to_vec(arr) == strings{"a", "b", "c"});
        rein_array_free(arr);
    }

    TEST_CASE("array items are copies that outlive nothing but the array itself")
    {
        loaded_config c("[A]\nv = first; second\n");

        char **a1 = rein_get_array(c.cfg, "A", "v", ';', nullptr);
        char **a2 = rein_get_array(c.cfg, "A", "v", ';', nullptr);
        REQUIRE(a1 != nullptr);
        REQUIRE(a2 != nullptr);
        CHECK(a1 != a2);
        CHECK(a1[0] != a2[0]);
        a1[0][0] = 'X';
        CHECK(std::string(a2[0]) == "first");
        CHECK(c.str("A", "v") == "first; second");
        rein_array_free(a1);
        rein_array_free(a2);
    }

    TEST_CASE("rein_get_int_array reads every number")
    {
        loaded_config c("[A]\nnums = 1; 2; 3\nneg = -5, 0, 7\n");

        int out[8] = {};
        CHECK(rein_get_int_array(c.cfg, "A", "nums", ';', out, 8) == 3);
        CHECK(out[0] == 1);
        CHECK(out[1] == 2);
        CHECK(out[2] == 3);

        CHECK(rein_get_int_array(c.cfg, "A", "neg", ',', out, 8) == 3);
        CHECK(out[0] == -5);
        CHECK(out[1] == 0);
        CHECK(out[2] == 7);
    }

    TEST_CASE("rein_get_int_array never writes more than max_out items")
    {
        loaded_config c("[A]\nnums = 1; 2; 3; 4; 5\n");

        int out[8];
        for (int &v : out)
            v = -1;

        CHECK(rein_get_int_array(c.cfg, "A", "nums", ';', out, 2) == 2);
        CHECK(out[0] == 1);
        CHECK(out[1] == 2);
        CHECK(out[2] == -1);
        CHECK(rein_get_int_array(c.cfg, "A", "nums", ';', out, 0) == 0);
    }

    TEST_CASE("rein_get_int_array skips items that are not numbers or do not fit")
    {
        loaded_config c("[A]\njunk = 1; x; 3\nbig = 1; 99999999999; 2\ntrail = 4; 5;\n");

        int out[8] = {};
        CHECK(rein_get_int_array(c.cfg, "A", "junk", ';', out, 8) == 2);
        CHECK(out[0] == 1);
        CHECK(out[1] == 3);

        CHECK(rein_get_int_array(c.cfg, "A", "big", ';', out, 8) == 2);
        CHECK(out[0] == 1);
        CHECK(out[1] == 2);

        CHECK(rein_get_int_array(c.cfg, "A", "trail", ';', out, 8) == 2);
        CHECK(out[1] == 5);
    }

    TEST_CASE("rein_get_int_array returns 0 for missing keys and NULL buffers")
    {
        loaded_config c("[A]\nnums = 1; 2\n");

        int out[4] = {};
        CHECK(rein_get_int_array(c.cfg, "A", "missing", ';', out, 4) == 0);
        CHECK(rein_get_int_array(c.cfg, "Missing", "nums", ';', out, 4) == 0);
        CHECK(rein_get_int_array(c.cfg, "A", "nums", ';', nullptr, 4) == 0);
    }

    TEST_CASE("rein_get_float_array reads decimals, exponents and negatives")
    {
        loaded_config c("[A]\nbackoff = 0.5; 1.5; 3\nmixed = -2.25, 1e2, .5\n");

        float out[8] = {};
        CHECK(rein_get_float_array(c.cfg, "A", "backoff", ';', out, 8) == 3);
        CHECK(out[0] == 0.5f);
        CHECK(out[1] == 1.5f);
        CHECK(out[2] == 3.0f);

        CHECK(rein_get_float_array(c.cfg, "A", "mixed", ',', out, 8) == 3);
        CHECK(out[0] == -2.25f);
        CHECK(out[1] == 100.0f);
        CHECK(out[2] == 0.5f);
    }

    TEST_CASE("rein_get_float_array respects max_out and skips junk")
    {
        loaded_config c("[A]\nv = 1; 2; 3; 4\nj = 1.5; nope; 2.5\n");

        float out[8] = {};
        CHECK(rein_get_float_array(c.cfg, "A", "v", ';', out, 3) == 3);
        CHECK(out[2] == 3.0f);

        CHECK(rein_get_float_array(c.cfg, "A", "j", ';', out, 8) == 2);
        CHECK(out[0] == 1.5f);
        CHECK(out[1] == 2.5f);

        CHECK(rein_get_float_array(c.cfg, "A", "missing", ';', out, 8) == 0);
        CHECK(rein_get_float_array(c.cfg, "A", "v", ';', nullptr, 8) == 0);
    }

    TEST_CASE("a color stored as 'r; g; b; a' reads as a float array")
    {
        loaded_config c(R"REIN(
            [Colors]
            red = 225; 0; 0; 1

            [Button]
            color = ${Colors.red}
        )REIN");

        float rgba[4] = {};
        CHECK(rein_get_float_array(c.cfg, "Button", "color", ';', rgba, 4) == 4);
        CHECK(rgba[0] == 225.0f);
        CHECK(rgba[1] == 0.0f);
        CHECK(rgba[2] == 0.0f);
        CHECK(rgba[3] == 1.0f);
    }

    TEST_CASE("arrays can be built from several variables")
    {
        loaded_config c(R"REIN(
            @set A = 10
            @set B = 20

            [S]
            list = ${A}; ${B}; 30
        )REIN");

        int out[4] = {};
        CHECK(rein_get_int_array(c.cfg, "S", "list", ';', out, 4) == 3);
        CHECK(out[0] == 10);
        CHECK(out[1] == 20);
        CHECK(out[2] == 30);
    }

    TEST_CASE("a long array is read in full")
    {
        std::string text = "[A]\nv = ";
        for (int i = 0; i < 5000; ++i)
            text += std::to_string(i) + (i + 1 < 5000 ? "; " : "");
        text += "\n";
        loaded_config c(text);

        int n = 0;
        char **arr = rein_get_array(c.cfg, "A", "v", ';', &n);
        REQUIRE(arr != nullptr);
        CHECK(n == 5000);
        CHECK(std::string(arr[0]) == "0");
        CHECK(std::string(arr[4999]) == "4999");
        CHECK(arr[5000] == nullptr);
        rein_array_free(arr);

        std::vector<int> nums(5000);
        CHECK(rein_get_int_array(c.cfg, "A", "v", ';', nums.data(), 5000) == 5000);
        CHECK(nums[1234] == 1234);
    }
}
