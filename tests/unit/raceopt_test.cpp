#include "pch.h"

#include <cstring>

#include "doctest/doctest.h"
#include "game/info.h"
#include "game/list.h"
#include "game/raceopt.h"

namespace {
    struct s_expected_review {
        int16_t review_idx;
        uint16_t entry_count;
        uint32_t hash;
    };

    constexpr s_expected_review kExpectedReviews[] = {
        {0, 59, 0x97EDD57D},
        {1, 52, 0x571D60D9},
        {2, 45, 0x7574C917},
        {3, 79, 0xD2055110},
    };

    uint32_t Review_Hash_(const s_tech_review_achievement* review, uint16_t entry_count) {
        uint32_t hash = 2166136261u;

        for (uint16_t i = 0; i < entry_count; ++i) {
            uint8_t id = review[i].group < TECH_REVIEW_GROUP_COUNT ?
                review[i].group : static_cast<uint8_t>(review[i].application);
            uint8_t flags = review[i].group < TECH_REVIEW_GROUP_COUNT ? 4 :
                review[i].application == TECH_APP_NO_TECH ? 8 : 2;
            hash = (hash ^ id) * 16777619u;
            hash = (hash ^ flags) * 16777619u;
        }

        return hash;
    }

    bool Review_Contains_App_(const s_tech_review_achievement* review, uint16_t entry_count, uint8_t app_id) {
        for (uint16_t i = 0; i < entry_count; ++i) {
            if (review[i].group == TECH_REVIEW_GROUP_NONE && review[i].application == app_id) {
                return true;
            }
        }

        return false;
    }
}

DOCTEST_TEST_CASE("tech review categories use the 1.51 ordering") {
    for (const s_expected_review& expected : kExpectedReviews) {
        const s_tech_review_achievement* review = INFO::review_list[expected.review_idx];

        DOCTEST_CHECK(Review_Hash_(review, expected.entry_count) == expected.hash);
        DOCTEST_CHECK(review[expected.entry_count - 1].application == TECH_APP_NO_TECH);
        DOCTEST_CHECK(review[expected.entry_count - 1].group == TECH_REVIEW_GROUP_NONE);
        DOCTEST_CHECK(INFO::list_sizes[expected.review_idx] == 256 * sizeof(s_list_item));
    }
}

DOCTEST_TEST_CASE("galactic currency exchange appears in general instead of buildings") {
    DOCTEST_CHECK(Review_Contains_App_(
        INFO::review_list[0], INFO::TECH_REVIEW_ACHIEVEMENT_COUNT, TECH_APP_GALACTIC_CURRENCY_EXCHANGE
    ));
    DOCTEST_CHECK_FALSE(Review_Contains_App_(
        INFO::review_list[1], INFO::TECH_REVIEW_COLONY_COUNT, TECH_APP_GALACTIC_CURRENCY_EXCHANGE
    ));
}

DOCTEST_TEST_CASE("tractor beam appears in weapons instead of equipment") {
    DOCTEST_CHECK(Review_Contains_App_(
        INFO::review_list[2], INFO::TECH_REVIEW_WEAPON_COUNT, TECH_APP_TRACTOR_BEAM
    ));
    DOCTEST_CHECK_FALSE(Review_Contains_App_(
        INFO::review_list[3], INFO::TECH_REVIEW_EQUIPMENT_COUNT, TECH_APP_TRACTOR_BEAM
    ));
}

DOCTEST_TEST_CASE("race numeric traits use signed half units and BC labels") {
    char output[16];

    raceopt::Format_Numeric_Trait(
        output, sizeof(output), TRAIT_FOOD_BONUS, -1
    );
    DOCTEST_CHECK(std::strcmp(output, "-0.5") == 0);

    raceopt::Format_Numeric_Trait(
        output, sizeof(output), TRAIT_FOOD_BONUS, 4
    );
    DOCTEST_CHECK(std::strcmp(output, "+2") == 0);

    raceopt::Format_Numeric_Trait(
        output, sizeof(output), TRAIT_TAX_BONUS, 1
    );
    DOCTEST_CHECK(std::strcmp(output, "+0.5 BC") == 0);

    raceopt::Format_Numeric_Trait(
        output, sizeof(output), TRAIT_PRODUCTION_BONUS, -2
    );
    DOCTEST_CHECK(std::strcmp(output, "-2") == 0);
}

DOCTEST_TEST_CASE("race statistics layout shrinks as the trait list grows") {
    int8_t traits[TRAIT_COUNT] = {};

    for (int i = 1; i <= 10; ++i) {
        traits[i] = 1;
    }
    raceopt::s_race_stat_layout layout =
        raceopt::Race_Stat_Layout(traits);
    DOCTEST_CHECK(layout.font_style == 2);
    DOCTEST_CHECK(layout.line_step == 13);

    traits[11] = 1;
    layout = raceopt::Race_Stat_Layout(traits);
    DOCTEST_CHECK(layout.font_style == 1);
    DOCTEST_CHECK(layout.line_step == 11);

    traits[12] = 1;
    traits[13] = 1;
    layout = raceopt::Race_Stat_Layout(traits);
    DOCTEST_CHECK(layout.font_style == 0);
    DOCTEST_CHECK(layout.line_step == 7);
}

DOCTEST_TEST_CASE("government upgrades preserve the race score modifier") {
    s_player player = {};
    s_player* const saved_player = MOX::player;
    MOX::player = &player;

    constexpr struct {
        GOVERNMENT base;
        GOVERNMENT upgraded;
        int16_t modifier;
    } cases[] = {
        {GOVERNMENT_FEUDAL, GOVERNMENT_CONFEDERATION, 240},
        {GOVERNMENT_DICTATORSHIP, GOVERNMENT_IMPERIUM, 200},
        {GOVERNMENT_DEMOCRACY, GOVERNMENT_FEDERATION, 130},
        {GOVERNMENT_UNIFICATION, GOVERNMENT_GALACTIC_UNIFICATION, 140},
    };

    for (const auto& test : cases) {
        DOCTEST_CAPTURE(test.upgraded);
        player.traits[TRAIT_CURRENT_GOVERNMENT] = test.base;
        DOCTEST_CHECK(raceopt::Player_Score_Modifier(0) == test.modifier);
        player.traits[TRAIT_CURRENT_GOVERNMENT] = test.upgraded;
        DOCTEST_CHECK(raceopt::Player_Score_Modifier(0) == test.modifier);
    }

    MOX::player = saved_player;
}
DOCTEST_TEST_CASE("evolutionary mutation allows only what its screen could pick") {
    using raceopt::Mutation_Refusal;
    using raceopt::s_race_picks;
    // Population +50% (3), Industry +1 (3), Subterranean (6), Uncreative (-4), Dictatorship (0):
    // 8 spent, 2 left, so 6 to spend with the mutation's 4.
    s_race_picks base{};
    base.government = raceopt::GOVERNMENT_PICK_DICTATORSHIP;
    base.primary[raceopt::PRIMARY_PICK_GROWTH] = 2;
    base.primary[raceopt::PRIMARY_PICK_PRODUCTION] = 2;
    base.specials[raceopt::SPECIAL_PICK_SUBTERRANEAN] = 1;
    base.specials[raceopt::SPECIAL_PICK_UNCREATIVE] = 1;

    DOCTEST_CHECK(Mutation_Refusal(base, base) == 0);

    s_race_picks pick = base;
    pick.primary[raceopt::PRIMARY_PICK_GROWTH] = 3; // +3
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == 0);
    pick.specials[raceopt::SPECIAL_PICK_AQUATIC] = 1; // +5: 8 of 6
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == 75);
    pick = base;
    pick.specials[raceopt::SPECIAL_PICK_AQUATIC] = 1;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == 0);

    // Fixed: the government, home world picks, a stat's level, abilities, new disadvantages.
    pick = base;
    pick.government = raceopt::GOVERNMENT_PICK_FEUDAL;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);
    pick = base;
    pick.specials[raceopt::SPECIAL_PICK_LARGE_HOME_WORLD] = 1;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);
    pick = base;
    pick.primary[raceopt::PRIMARY_PICK_GROWTH] = 0;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);
    pick = base;
    pick.primary[raceopt::PRIMARY_PICK_PRODUCTION] = 1;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);
    pick = base;
    pick.specials[raceopt::SPECIAL_PICK_SUBTERRANEAN] = 0;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);
    pick = base;
    pick.specials[raceopt::SPECIAL_PICK_UNCREATIVE] = 0;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);
    pick = base;
    pick.specials[raceopt::SPECIAL_PICK_REPULSIVE] = 1;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);

    // Creative switches Uncreative off, as its screen does: 8 + 4, more than 6.
    pick = base;
    pick.specials[raceopt::SPECIAL_PICK_UNCREATIVE] = 0;
    pick.specials[raceopt::SPECIAL_PICK_CREATIVE] = 1;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == 75);
    pick.specials[raceopt::SPECIAL_PICK_UNCREATIVE] = 1;
    DOCTEST_CHECK(Mutation_Refusal(base, pick) == -1);

    // A stat penalty may go (it costs its picks back).
    s_race_picks penalty = base;
    penalty.primary[raceopt::PRIMARY_PICK_RESEARCH] = 1; // -3: 9 to spend
    pick = penalty;
    pick.primary[raceopt::PRIMARY_PICK_RESEARCH] = 0;
    DOCTEST_CHECK(Mutation_Refusal(penalty, pick) == 0);
    pick.primary[raceopt::PRIMARY_PICK_RESEARCH] = 2; // +6 from the penalty
    DOCTEST_CHECK(Mutation_Refusal(penalty, pick) == 0);

    // Lithovores have no food pick.
    s_race_picks litho = base;
    litho.specials[raceopt::SPECIAL_PICK_LITHOVORE] = 1;
    litho.primary[raceopt::PRIMARY_PICK_FOOD] = 2;
    DOCTEST_CHECK(Mutation_Refusal(base, litho) == 73);

    // The negative limit still holds.
    s_race_picks negative = penalty;
    negative.specials[raceopt::SPECIAL_PICK_REPULSIVE] = 1; // -3 -4 -6
    DOCTEST_CHECK(Mutation_Refusal(negative, negative) == 74);
}
