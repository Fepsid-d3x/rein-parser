#include "test_util.h"

TEST(inheritance_chains__a_chain_a_b_c_declared_in_reverse_order)
{
    loaded_t c = load("\n"
                      "[C : [B]]\n"
                      "c = 3\n"
                      "\n"
                      "[B : [A]]\n"
                      "b = 2\n"
                      "\n"
                      "[A]\n"
                      "a = 1\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "C", "a", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "C", "b", 0));
    ASSERT_INT(3, rein_get_int(c.cfg, "C", "c", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "B", "a", 0));
    ASSERT_INT(0, rein_get_int(c.cfg, "B", "c", 0));
    ASSERT_INT(0, rein_get_int(c.cfg, "A", "b", 0));
}

TEST(inheritance_chains__a_chain_declared_in_natural_order)
{
    loaded_t c = load("\n"
                      "[A]\n"
                      "a = 1\n"
                      "\n"
                      "[B : [A]]\n"
                      "b = 2\n"
                      "\n"
                      "[C : [B]]\n"
                      "c = 3\n"
                      "\n"
                      "[D : [C]]\n"
                      "d = 4\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "D", "a", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "D", "b", 0));
    ASSERT_INT(3, rein_get_int(c.cfg, "D", "c", 0));
    ASSERT_INT(4, rein_get_int(c.cfg, "D", "d", 0));
}

TEST(inheritance_chains__the_nearest_ancestor_wins_when_several_levels_define_a_key)
{
    loaded_t c = load("\n"
                      "[A]\n"
                      "x = from_a\n"
                      "y = from_a\n"
                      "z = from_a\n"
                      "\n"
                      "[B : [A]]\n"
                      "y = from_b\n"
                      "z = from_b\n"
                      "\n"
                      "[C : [B]]\n"
                      "z = from_c\n");

    ASSERT_STR("from_a", rein_get(c.cfg, "C", "x", ""));
    ASSERT_STR("from_b", rein_get(c.cfg, "C", "y", ""));
    ASSERT_STR("from_c", rein_get(c.cfg, "C", "z", ""));
    ASSERT_STR("from_b", rein_get(c.cfg, "B", "z", ""));
    ASSERT_STR("from_a", rein_get(c.cfg, "A", "z", ""));
}

TEST(inheritance_chains__a_child_never_changes_its_parent_or_its_siblings)
{
    loaded_t c = load("\n"
                      "[Base]\n"
                      "shared = 1\n"
                      "\n"
                      "[Left : [Base]]\n"
                      "left_only = 2\n"
                      "shared = 10\n"
                      "\n"
                      "[Right : [Base]]\n"
                      "right_only = 3\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "Base", "shared", 0));
    ASSERT_INT(-1, rein_get_int(c.cfg, "Base", "left_only", -1));
    ASSERT_INT(1, rein_get_int(c.cfg, "Right", "shared", 0));
    ASSERT_INT(-1, rein_get_int(c.cfg, "Right", "left_only", -1));
    ASSERT_INT(-1, rein_get_int(c.cfg, "Left", "right_only", -1));
}

TEST(inheritance_chains__many_children_of_one_parent)
{
    text_t text = {0};
    text_add(&text, "[Parent]\nbase = 7\n");
    for (int i = 0; i < 200; ++i)
        text_add(&text, "[Kid%d : [Parent]]\nid = %d\n", i, i);
    loaded_t c = load(text.data);

    ASSERT_INT(7, rein_get_int(c.cfg, "Kid0", "base", 0));
    ASSERT_INT(7, rein_get_int(c.cfg, "Kid199", "base", 0));
    ASSERT_INT(199, rein_get_int(c.cfg, "Kid199", "id", 0));
}

TEST(inheritance_chains__a_very_deep_chain)
{
    text_t text = {0};
    for (int i = 299; i >= 1; --i)
        text_add(&text, "[L%d : [L%d]]\nown%d = %d\n", i, i - 1, i, i);
    text_add(&text, "[L0]\nroot = 42\n");
    loaded_t c = load(text.data);

    TEST_ASSERT(c.ok);
    ASSERT_INT(42, rein_get_int(c.cfg, "L299", "root", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "L299", "own1", 0));
    ASSERT_INT(150, rein_get_int(c.cfg, "L299", "own150", 0));
}

TEST(inheritance_chains__header_spacing_and_compact_forms)
{
    loaded_t c = load("\n"
                      "[Base]\n"
                      "v = 1\n"
                      "\n"
                      "[ Spaced   :   [ Base ] ]\n"
                      "a = 2\n"
                      "\n"
                      "[Compact:[Base]]\n"
                      "b = 3\n"
                      "\n"
                      "[Tabbed\t:\t[Base]]\n"
                      "c = 4\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "Spaced", "v", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "Compact", "v", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "Tabbed", "v", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "Spaced", "a", 0));
    ASSERT_INT(3, rein_get_int(c.cfg, "Compact", "b", 0));
    ASSERT_INT(4, rein_get_int(c.cfg, "Tabbed", "c", 0));
}

TEST(inheritance_chains__section_names_with_dots_work_as_children_and_parents)
{
    loaded_t c = load("\n"
                      "[Ui.Base]\n"
                      "font = serif\n"
                      "size = 12\n"
                      "\n"
                      "[Ui.Button : [Ui.Base]]\n"
                      "size = 14\n");

    ASSERT_STR("serif", rein_get(c.cfg, "Ui.Button", "font", ""));
    ASSERT_INT(14, rein_get_int(c.cfg, "Ui.Button", "size", 0));
}

TEST(inheritance_chains__a_parent_that_is_extended_later_still_passes_the_new_keys_down)
{
    loaded_t c = load("\n"
                      "[Base]\n"
                      "a = 1\n"
                      "\n"
                      "[Child : [Base]]\n"
                      "own = 2\n"
                      "\n"
                      "[Base]\n"
                      "b = 3\n");

    ASSERT_INT(1, rein_get_int(c.cfg, "Child", "a", 0));
    ASSERT_INT(3, rein_get_int(c.cfg, "Child", "b", 0));
}

TEST(inheritance_chains__redeclaring_a_section_with_a_different_parent_replaces_the_parent)
{
    loaded_t c = load("\n"
                      "[X]\n"
                      "from = x\n"
                      "\n"
                      "[Y]\n"
                      "from = y\n"
                      "only_y = 1\n"
                      "\n"
                      "[Child : [X]]\n"
                      "own = 1\n"
                      "\n"
                      "[Child : [Y]]\n"
                      "own2 = 2\n");

    ASSERT_STR("y", rein_get(c.cfg, "Child", "from", ""));
    ASSERT_INT(1, rein_get_int(c.cfg, "Child", "only_y", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "Child", "own", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "Child", "own2", 0));
}

TEST(inheritance_chains__an_inheritance_cycle_is_ignored_and_every_section_keeps_its_own_keys)
{
    loaded_t c = load("\n"
                      "[A : [B]]\n"
                      "a = 1\n"
                      "\n"
                      "[B : [A]]\n"
                      "b = 2\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "a", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "B", "b", 0));
}

TEST(inheritance_chains__a_longer_cycle_and_a_section_inheriting_from_itself_do_not_hang)
{
    loaded_t c = load("\n"
                      "[A : [B]]\n"
                      "a = 1\n"
                      "\n"
                      "[B : [C]]\n"
                      "b = 2\n"
                      "\n"
                      "[C : [A]]\n"
                      "c = 3\n"
                      "\n"
                      "[Self : [Self]]\n"
                      "s = 4\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "A", "a", 0));
    ASSERT_INT(3, rein_get_int(c.cfg, "C", "c", 0));
    ASSERT_INT(4, rein_get_int(c.cfg, "Self", "s", 0));
}

TEST(inheritance_chains__a_child_of_a_cyclic_section_still_resolves)
{
    loaded_t c = load("\n"
                      "[A : [B]]\n"
                      "a = 1\n"
                      "\n"
                      "[B : [A]]\n"
                      "b = 2\n"
                      "\n"
                      "[Kid : [A]]\n"
                      "k = 3\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(3, rein_get_int(c.cfg, "Kid", "k", 0));
    ASSERT_INT(1, rein_get_int(c.cfg, "Kid", "a", 0));
}

TEST(inheritance_chains__inherited_values_keep_their_type_conversions)
{
    loaded_t c = load("\n"
                      "[Base]\n"
                      "count = 12\n"
                      "ratio = 0.25\n"
                      "flag = yes\n"
                      "list = 1; 2; 3\n"
                      "name = \"Base Name\"\n"
                      "\n"
                      "[Child : [Base]]\n"
                      "other = 1\n");

    ASSERT_INT(12, rein_get_int(c.cfg, "Child", "count", 0));
    TEST_ASSERT(rein_get_float(c.cfg, "Child", "ratio", 0) == 0.25f);
    ASSERT_INT(1, rein_get_bool(c.cfg, "Child", "flag", 0));
    ASSERT_STR("Base Name", rein_get(c.cfg, "Child", "name", ""));

    int out[4] = {0};
    ASSERT_INT(3, rein_get_int_array(c.cfg, "Child", "list", ';', out, 4));
    ASSERT_INT(3, out[2]);
}

TEST(inheritance_chains__variables_are_expanded_in_the_parent_before_the_child_inherits)
{
    loaded_t c = load("\n"
                      "@set GREETING = \"hello\"\n"
                      "\n"
                      "[Base]\n"
                      "msg = ${GREETING} world\n"
                      "\n"
                      "[Child : [Base]]\n"
                      "x = 1\n");

    ASSERT_STR("hello world", rein_get(c.cfg, "Child", "msg", ""));
}

TEST(inheritance_chains__child_key_sees_keys_that_the_child_inherits)
{
    loaded_t c = load("\n"
                      "[Base]\n"
                      "color = red\n"
                      "\n"
                      "[Child : [Base]]\n"
                      "size = 5\n"
                      "\n"
                      "[Report]\n"
                      "picked = ${Child.color}\n"
                      "own = ${Child.size}\n");

    ASSERT_STR("red", rein_get(c.cfg, "Report", "picked", ""));
    ASSERT_STR("5", rein_get(c.cfg, "Report", "own", ""));
}

TEST(inheritance_chains__an_unknown_parent_keeps_the_child_s_own_keys_and_the_parse_succeeds)
{
    loaded_t c = load("[Orphan : [Nobody]]\nx = 1\n[Other]\ny = 2\n");

    TEST_ASSERT(c.ok);
    ASSERT_INT(1, rein_get_int(c.cfg, "Orphan", "x", 0));
    ASSERT_INT(2, rein_get_int(c.cfg, "Other", "y", 0));
}

TEST(inheritance_chains__presets_one_base_several_variations)
{
    loaded_t c = load("\n"
                      "[Preset]\n"
                      "width = 1280\n"
                      "height = 720\n"
                      "fullscreen = no\n"
                      "vsync = yes\n"
                      "\n"
                      "[Preset.Low : [Preset]]\n"
                      "width = 640\n"
                      "height = 360\n"
                      "vsync = no\n"
                      "\n"
                      "[Preset.High : [Preset]]\n"
                      "width = 1920\n"
                      "height = 1080\n"
                      "fullscreen = yes\n");

    ASSERT_INT(640, rein_get_int(c.cfg, "Preset.Low", "width", 0));
    ASSERT_INT(0, rein_get_bool(c.cfg, "Preset.Low", "vsync", 1));
    ASSERT_INT(0, rein_get_bool(c.cfg, "Preset.Low", "fullscreen", 1));
    ASSERT_INT(1080, rein_get_int(c.cfg, "Preset.High", "height", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "Preset.High", "fullscreen", 0));
    ASSERT_INT(1, rein_get_bool(c.cfg, "Preset.High", "vsync", 0));
}

void run_inheritance_chains(void)
{
    SUITE_START();
    RUN(inheritance_chains__a_chain_a_b_c_declared_in_reverse_order);
    RUN(inheritance_chains__a_chain_declared_in_natural_order);
    RUN(inheritance_chains__the_nearest_ancestor_wins_when_several_levels_define_a_key);
    RUN(inheritance_chains__a_child_never_changes_its_parent_or_its_siblings);
    RUN(inheritance_chains__many_children_of_one_parent);
    RUN(inheritance_chains__a_very_deep_chain);
    RUN(inheritance_chains__header_spacing_and_compact_forms);
    RUN(inheritance_chains__section_names_with_dots_work_as_children_and_parents);
    RUN(inheritance_chains__a_parent_that_is_extended_later_still_passes_the_new_keys_down);
    RUN(inheritance_chains__redeclaring_a_section_with_a_different_parent_replaces_the_parent);
    RUN(inheritance_chains__an_inheritance_cycle_is_ignored_and_every_section_keeps_its_own_keys);
    RUN(inheritance_chains__a_longer_cycle_and_a_section_inheriting_from_itself_do_not_hang);
    RUN(inheritance_chains__a_child_of_a_cyclic_section_still_resolves);
    RUN(inheritance_chains__inherited_values_keep_their_type_conversions);
    RUN(inheritance_chains__variables_are_expanded_in_the_parent_before_the_child_inherits);
    RUN(inheritance_chains__child_key_sees_keys_that_the_child_inherits);
    RUN(inheritance_chains__an_unknown_parent_keeps_the_child_s_own_keys_and_the_parse_succeeds);
    RUN(inheritance_chains__presets_one_base_several_variations);
    SUITE_END();
}
