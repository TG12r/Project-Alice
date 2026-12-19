#include "catch.hpp"
#include "system_state.hpp"
#include "date_interface.hpp"
#include "cyto_any.hpp"
#include "commands.hpp"
#include "military.hpp"
#include "economy.hpp"
#include "economy_templates.hpp"
#include "economy_trade_contracts.hpp"
#include "construction.hpp"
#include "demographics.hpp"
/*
TEST_CASE("string pool tests", "[misc_tests]") {
	std::unique_ptr<sys::state> state = std::make_unique<sys::state>();

	auto a = state->add_to_pool(std::string_view("blah_blah"));
	auto b = state->add_to_pool(std::string_view("1234"));

	auto old_size_a = state->text_data.size();
	auto c = state->add_to_pool(std::string());
	REQUIRE(old_size_a == state->text_data.size());

	auto d = state->add_to_pool(std::string("last"));

	REQUIRE(state->to_string_view(a) == "blah_blah");
	REQUIRE(state->to_string_view(b) == "1234");
	REQUIRE(state->to_string_view(c).length() == size_t(0));
	REQUIRE(state->to_string_view(d) == "last");

	auto old_size = state->text_data.size();
	auto x = state->add_unique_to_pool("1234");
	REQUIRE(old_size == state->text_data.size());

	auto y = state->add_unique_to_pool("new");

	REQUIRE(state->to_string_view(x) == "1234");
	REQUIRE(state->to_string_view(y) == "new");

	auto la = state->add_to_pool_lowercase(std::string_view("MiXeD"));
	auto lb = state->add_to_pool_lowercase(std::string("LaTeX"));

	REQUIRE(state->to_string_view(la) == "mixed");
	REQUIRE(state->to_string_view(lb) == "latex");
}
*/
TEST_CASE("date tests", "[misc_tests]") {
	sys::absolute_time_point base_time{sys::year_month_day{2020, 1, 2}};
	sys::date first{0};

	auto ymda = first.to_ymd(base_time);
	REQUIRE(ymda.year == 2020);
	REQUIRE(ymda.month == 1);
	REQUIRE(ymda.day == 2);

	sys::date start_date{sys::year_month_day{2023, 1, 16}, base_time};

	auto ymdb = start_date.to_ymd(base_time);
	REQUIRE(ymdb.year == 2023);
	REQUIRE(ymdb.month == 1);
	REQUIRE(ymdb.day == 16);

	sys::date end_date = start_date + 1673;

	auto ymdc = end_date.to_ymd(base_time);
	REQUIRE(ymdc.year == 2027);
	REQUIRE(ymdc.month == 8);
	REQUIRE(ymdc.day == 16);
}

TEST_CASE("cyto payload tests", "[misc_tests]") {
	SECTION("int_emplace") {
		Cyto::Any payload = int(64);
		REQUIRE(payload.holds_type<int>());
		REQUIRE(any_cast<int>(payload) == 64);
	}
	SECTION("same_struct_type_diff") {
		struct ctest_c1 {
			int a = 42;
			int b = 64;
		};
		struct ctest_c2 {
			int a = 42;
			int b = 64;
		};
		Cyto::Any payload = ctest_c1{};
		REQUIRE(payload.holds_type<ctest_c1>());
		REQUIRE(!payload.holds_type<ctest_c2>());
		REQUIRE(!payload.holds_type<int>());
		REQUIRE(any_cast<ctest_c1>(payload).a == 42);
		REQUIRE(any_cast<ctest_c1>(payload).b == 64);
		payload.emplace<ctest_c2>(ctest_c2{});
		REQUIRE(!payload.holds_type<ctest_c1>());
		REQUIRE(payload.holds_type<ctest_c2>());
		REQUIRE(!payload.holds_type<int>());
		REQUIRE(any_cast<ctest_c2>(payload).a == 42);
		REQUIRE(any_cast<ctest_c2>(payload).b == 64);
		payload.emplace<int>(12);
		REQUIRE(!payload.holds_type<ctest_c1>());
		REQUIRE(!payload.holds_type<ctest_c2>());
		REQUIRE(payload.holds_type<int>());
		REQUIRE(any_cast<int>(payload) == 12);
	}
	SECTION("primitives_test") {
		Cyto::Any c_payload = char(124);
		REQUIRE(c_payload.holds_type<char>());
		REQUIRE(!c_payload.holds_type<short>());
		REQUIRE(!c_payload.holds_type<int>());
		REQUIRE(!c_payload.holds_type<long>());
		REQUIRE(!c_payload.holds_type<long long>());
		REQUIRE(!c_payload.holds_type<float>());
		REQUIRE(!c_payload.holds_type<double>());
		REQUIRE(!c_payload.holds_type<void *>());
		REQUIRE(!c_payload.holds_type<char *>());
		REQUIRE(!c_payload.holds_type<short *>());
		REQUIRE(!c_payload.holds_type<int *>());
		REQUIRE(!c_payload.holds_type<long *>());
		REQUIRE(!c_payload.holds_type<long long *>());
		REQUIRE(!c_payload.holds_type<float *>());
		REQUIRE(!c_payload.holds_type<double *>());
		REQUIRE(any_cast<char>(c_payload) == 124);

		Cyto::Any s_payload = short(0xff);
		REQUIRE(!s_payload.holds_type<char>());
		REQUIRE(s_payload.holds_type<short>());
		REQUIRE(!s_payload.holds_type<int>());
		REQUIRE(!s_payload.holds_type<long>());
		REQUIRE(!s_payload.holds_type<long long>());
		REQUIRE(!s_payload.holds_type<float>());
		REQUIRE(!s_payload.holds_type<double>());
		REQUIRE(!s_payload.holds_type<void *>());
		REQUIRE(!s_payload.holds_type<char *>());
		REQUIRE(!s_payload.holds_type<short *>());
		REQUIRE(!s_payload.holds_type<int *>());
		REQUIRE(!s_payload.holds_type<long *>());
		REQUIRE(!s_payload.holds_type<long long *>());
		REQUIRE(!s_payload.holds_type<float *>());
		REQUIRE(!s_payload.holds_type<double *>());
		REQUIRE(any_cast<short>(s_payload) == 0xff);

		Cyto::Any i_payload = int(1);
		REQUIRE(!i_payload.holds_type<char>());
		REQUIRE(!i_payload.holds_type<short>());
		REQUIRE(i_payload.holds_type<int>());
		REQUIRE(!i_payload.holds_type<long>());
		REQUIRE(!i_payload.holds_type<long long>());
		REQUIRE(!i_payload.holds_type<float>());
		REQUIRE(!i_payload.holds_type<double>());
		REQUIRE(!i_payload.holds_type<void *>());
		REQUIRE(!i_payload.holds_type<char *>());
		REQUIRE(!i_payload.holds_type<short *>());
		REQUIRE(!i_payload.holds_type<int *>());
		REQUIRE(!i_payload.holds_type<long *>());
		REQUIRE(!i_payload.holds_type<long long *>());
		REQUIRE(!i_payload.holds_type<float *>());
		REQUIRE(!i_payload.holds_type<double *>());
		REQUIRE(any_cast<int>(i_payload) == 1);

		Cyto::Any l_payload = long(0xff);
		REQUIRE(!l_payload.holds_type<char>());
		REQUIRE(!l_payload.holds_type<short>());
		REQUIRE(!l_payload.holds_type<int>());
		REQUIRE(l_payload.holds_type<long>());
		REQUIRE(!l_payload.holds_type<long long>());
		REQUIRE(!l_payload.holds_type<float>());
		REQUIRE(!l_payload.holds_type<double>());
		REQUIRE(!l_payload.holds_type<void *>());
		REQUIRE(!l_payload.holds_type<char *>());
		REQUIRE(!l_payload.holds_type<short *>());
		REQUIRE(!l_payload.holds_type<int *>());
		REQUIRE(!l_payload.holds_type<long *>());
		REQUIRE(!l_payload.holds_type<long long *>());
		REQUIRE(!l_payload.holds_type<float *>());
		REQUIRE(!l_payload.holds_type<double *>());
		REQUIRE(any_cast<long>(l_payload) == 0xff);
	}

	SECTION("floating_primitives_test") {
		Cyto::Any f_payload = float(421.421f);
		REQUIRE(!f_payload.holds_type<char>());
		REQUIRE(!f_payload.holds_type<short>());
		REQUIRE(!f_payload.holds_type<int>());
		REQUIRE(!f_payload.holds_type<long>());
		REQUIRE(!f_payload.holds_type<long long>());
		REQUIRE(f_payload.holds_type<float>());
		REQUIRE(!f_payload.holds_type<double>());
		REQUIRE(!f_payload.holds_type<void *>());
		REQUIRE(!f_payload.holds_type<char *>());
		REQUIRE(!f_payload.holds_type<short *>());
		REQUIRE(!f_payload.holds_type<int *>());
		REQUIRE(!f_payload.holds_type<long *>());
		REQUIRE(!f_payload.holds_type<long long *>());
		REQUIRE(!f_payload.holds_type<float *>());
		REQUIRE(!f_payload.holds_type<double *>());
		REQUIRE(any_cast<float>(f_payload) == 421.421f);

		Cyto::Any d_payload = double(69.45f);
		REQUIRE(!d_payload.holds_type<char>());
		REQUIRE(!d_payload.holds_type<short>());
		REQUIRE(!d_payload.holds_type<int>());
		REQUIRE(!d_payload.holds_type<long>());
		REQUIRE(!d_payload.holds_type<long long>());
		REQUIRE(!d_payload.holds_type<float>());
		REQUIRE(d_payload.holds_type<double>());
		REQUIRE(!d_payload.holds_type<void *>());
		REQUIRE(!d_payload.holds_type<char *>());
		REQUIRE(!d_payload.holds_type<short *>());
		REQUIRE(!d_payload.holds_type<int *>());
		REQUIRE(!d_payload.holds_type<long *>());
		REQUIRE(!d_payload.holds_type<long long *>());
		REQUIRE(!d_payload.holds_type<float *>());
		REQUIRE(!d_payload.holds_type<double *>());
		REQUIRE(any_cast<double>(d_payload) == 69.45f);
	}

	SECTION("pointers_test") {
		Cyto::Any vp_payload = (void *)nullptr;
		REQUIRE(!vp_payload.holds_type<char>());
		REQUIRE(!vp_payload.holds_type<short>());
		REQUIRE(!vp_payload.holds_type<int>());
		REQUIRE(!vp_payload.holds_type<long>());
		REQUIRE(!vp_payload.holds_type<long long>());
		REQUIRE(!vp_payload.holds_type<float>());
		REQUIRE(!vp_payload.holds_type<double>());
		REQUIRE(vp_payload.holds_type<void *>());
		REQUIRE(!vp_payload.holds_type<char *>());
		REQUIRE(!vp_payload.holds_type<short *>());
		REQUIRE(!vp_payload.holds_type<int *>());
		REQUIRE(!vp_payload.holds_type<long *>());
		REQUIRE(!vp_payload.holds_type<long long *>());
		REQUIRE(!vp_payload.holds_type<float *>());
		REQUIRE(!vp_payload.holds_type<double *>());
		REQUIRE(any_cast<void *>(vp_payload) == (void *)nullptr);
	}
}

TEST_CASE("manpower recruitment system", "[misc_tests]") {
	std::unique_ptr<sys::state> state = std::make_unique<sys::state>();
	state->current_scene.game_in_progress = true;
	state->defines.pop_min_size_for_regiment = 1000.0f;

	auto cul = state->world.create_culture();
	auto farmer_type = state->world.create_pop_type();
	state->world.pop_type_set_strata(farmer_type, uint8_t(culture::pop_strata::poor));
	auto soldier_type = state->world.create_pop_type();
	state->culture_definitions.soldiers = soldier_type;

	auto nat = state->world.create_nation();
	state->world.nation_set_primary_culture(nat, cul);
	state->world.nation_set_military_spending(nat, int8_t(100));
	state->world.nation_set_treasury(nat, 5000.0f);

	auto prov = state->world.create_province();
	state->world.force_create_province_ownership(prov, nat);
	state->world.force_create_province_control(prov, nat);
	state->world.province_set_is_owner_core(prov, true);

	// Two small pops (neither >= 1000 soldiers), total 100,000 farmers + 500 soldiers
	auto pop1 = state->world.create_pop();
	state->world.pop_set_poptype(pop1, farmer_type);
	state->world.pop_set_culture(pop1, cul);
	state->world.pop_set_size(pop1, 100000.0f);
	state->world.force_create_pop_location(pop1, prov);

	auto pop2 = state->world.create_pop();
	state->world.pop_set_poptype(pop2, soldier_type);
	state->world.pop_set_culture(pop2, cul);
	state->world.pop_set_size(pop2, 500.0f);
	state->world.force_create_pop_location(pop2, prov);

	military::update_nation_manpower(*state, nat);
	// 100500 * 0.025 + 500 * 0.5 = 2512.5 + 250 = 2762.5
	REQUIRE(state->world.nation_get_max_manpower(nat) == Approx(2762.5f));
	REQUIRE(state->world.nation_get_manpower(nat) == Approx(2762.5f * 0.50f));
	float base_gain = state->world.nation_get_monthly_manpower_gain(nat);
	REQUIRE(base_gain == Approx((2762.5f / 180.0f) * 1.5f));

	// Daily growth increases manpower up to max
	float before_mp = state->world.nation_get_manpower(nat);
	military::apply_daily_manpower_growth(*state);
	REQUIRE(state->world.nation_get_manpower(nat) > before_mp);

	// Set up a land unit type
	dcon::unit_type_id utid{ 0 };
	state->military_definitions.unit_base_definitions.resize(1);
	state->world.nation_resize_active_unit(1);
	state->military_definitions.unit_base_definitions[utid].is_land = true;
	state->military_definitions.unit_base_definitions[utid].active = true;

	REQUIRE(command::can_start_land_unit_construction<false>(*state, nat, prov, cul, utid));

	float mp_before_build = state->world.nation_get_manpower(nat);
	float cash_before_build = state->world.nation_get_treasury(nat);
	float pop1_before_build = state->world.pop_get_size(pop1);
	command::execute_start_land_unit_construction(*state, nat, prov, cul, utid);

	REQUIRE(state->world.nation_get_manpower(nat) == Approx(mp_before_build - military::regiment_manpower_cost(*state)));
	REQUIRE(state->world.nation_get_treasury(nat) < cash_before_build);
	REQUIRE(state->world.pop_get_size(pop1) < pop1_before_build);
	REQUIRE(state->world.pop_get_size(pop1) >= 100.0f);

	auto cons = state->world.nation_get_province_land_construction(nat);
	REQUIRE(cons.begin() != cons.end());
	for(auto lc : cons) {
		REQUIRE(economy::construction_get_location(*state, lc.id) == prov);
	}

	// Cancelling refunds manpower
	command::execute_cancel_land_unit_construction(*state, nat, prov, cul, utid);
	REQUIRE(state->world.nation_get_manpower(nat) == Approx(mp_before_build));
	REQUIRE(state->world.nation_get_province_land_construction(nat).begin() == state->world.nation_get_province_land_construction(nat).end());

	// Construction days advance even when goods are missing (0 purchased)
	state->world.nation_resize_modifier_values(sys::national_mod_offsets::count);
	state->world.province_resize_modifier_values(sys::provincial_mod_offsets::count);
	auto cid = state->world.create_commodity();
	state->world.commodity_set_cost(cid, 10.0f);
	state->military_definitions.unit_base_definitions[utid].build_time = 2;
	state->military_definitions.unit_base_definitions[utid].build_cost.commodity_type[0] = cid;
	state->military_definitions.unit_base_definitions[utid].build_cost.commodity_amounts[0] = 5.0f;

	command::execute_start_land_unit_construction(*state, nat, prov, cul, utid);
	economy::advance_constructions_progress(*state);
	auto cons2 = state->world.nation_get_province_land_construction(nat);
	REQUIRE(cons2.begin() != cons2.end());
	for(auto lc : cons2) {
		REQUIRE(lc.get_construction_days() == 1);
	}

	// Manpower-backed regiment without regiment_source survives apply_regiment_damage and end_mobilization
	auto reg = military::create_new_regiment(*state, nat, utid);
	auto army = state->world.create_army();
	state->world.force_create_army_control(army, nat);
	state->world.try_create_army_membership(reg, army);
	REQUIRE(!state->world.regiment_get_pop_from_regiment_source(reg));

	military::apply_regiment_damage(*state);
	REQUIRE(state->world.regiment_is_valid(reg));

	state->world.nation_set_is_mobilized(nat, true);
	military::end_mobilization(*state, nat);
	REQUIRE(state->world.regiment_is_valid(reg));

	// Clean up cons2 directly so active + building counts are exact for scaling tests
	std::vector<dcon::province_land_construction_id> to_del;
	for(auto lc : state->world.nation_get_province_land_construction(nat)) {
		to_del.push_back(lc.id);
	}
	for(auto id : to_del) {
		state->world.delete_province_land_construction(id);
	}

	// Role-based manpower, tech cost scaling, and army-size overextension multipliers
	dcon::unit_type_id inf_id = utid;
	dcon::unit_type_id irreg_id{ 1 };
	dcon::unit_type_id guard_id{ 2 };
	dcon::unit_type_id art_id{ 3 };
	dcon::unit_type_id special_id{ 4 };
	state->military_definitions.unit_base_definitions.resize(5);
	state->world.nation_resize_active_unit(5);
	state->world.nation_resize_unit_stats(5);

	state->military_definitions.irregular = irreg_id;
	state->military_definitions.artillery = art_id;

	for(uint8_t i = 0; i < 5; ++i) {
		dcon::unit_type_id id{ i };
		state->military_definitions.unit_base_definitions[id].is_land = true;
		state->military_definitions.unit_base_definitions[id].active = true;
		state->military_definitions.unit_base_definitions[id].attack_or_gun_power = 4.0f;
		state->military_definitions.unit_base_definitions[id].defence_or_hull = 4.0f;
		state->military_definitions.unit_base_definitions[id].default_organisation = 20;
		state->military_definitions.unit_base_definitions[id].build_cost.commodity_type[0] = cid;
		state->military_definitions.unit_base_definitions[id].build_cost.commodity_amounts[0] = 10.0f;
	}
	state->military_definitions.unit_base_definitions[inf_id].type = military::unit_type::infantry;
	state->military_definitions.unit_base_definitions[inf_id].primary_culture = false;
	state->military_definitions.unit_base_definitions[irreg_id].type = military::unit_type::infantry;
	state->military_definitions.unit_base_definitions[guard_id].type = military::unit_type::infantry;
	state->military_definitions.unit_base_definitions[guard_id].primary_culture = true;
	state->military_definitions.unit_base_definitions[art_id].type = military::unit_type::support;
	state->military_definitions.unit_base_definitions[special_id].type = military::unit_type::special;

	REQUIRE(military::unit_base_manpower_cost(*state, special_id) == Approx(600.0f));
	REQUIRE(military::unit_base_manpower_cost(*state, art_id) == Approx(750.0f));
	REQUIRE(military::unit_base_manpower_cost(*state, irreg_id) == Approx(800.0f));
	REQUIRE(military::unit_base_manpower_cost(*state, inf_id) == Approx(1000.0f));
	REQUIRE(military::unit_base_manpower_cost(*state, guard_id) == Approx(1200.0f));

	// Tech scaling
	state->world.nation_set_recruitable_regiments(nat, uint16_t(10));
	state->world.nation_set_active_regiments(nat, uint16_t(0));
	state->world.nation_set_unit_stats(nat, inf_id, state->military_definitions.unit_base_definitions[inf_id]);
	REQUIRE(military::unit_tech_cost_multiplier(*state, nat, inf_id) == Approx(1.0f));
	float base_cash_cost = military::land_unit_cash_cost(*state, nat, prov, inf_id);

	auto boosted_stats = state->military_definitions.unit_base_definitions[inf_id];
	boosted_stats.attack_or_gun_power *= 2.0f;
	boosted_stats.defence_or_hull *= 2.0f;
	state->world.nation_set_unit_stats(nat, inf_id, boosted_stats);
	REQUIRE(military::unit_tech_cost_multiplier(*state, nat, inf_id) > 1.25f);
	REQUIRE(military::land_unit_cash_cost(*state, nat, prov, inf_id) > base_cash_cost * 1.25f);

	auto extreme_stats = boosted_stats;
	extreme_stats.attack_or_gun_power = 200.0f;
	state->world.nation_set_unit_stats(nat, inf_id, extreme_stats);
	REQUIRE(military::unit_tech_cost_multiplier(*state, nat, inf_id) == Approx(2.25f));

	// Overextension anti-abuse scaling
	REQUIRE(military::army_overextension_cash_multiplier(*state, nat) == Approx(1.0f));
	REQUIRE(military::army_overextension_manpower_multiplier(*state, nat) == Approx(1.0f));

	state->world.nation_set_active_regiments(nat, uint16_t(7)); // ratio = 0.70
	REQUIRE(military::army_overextension_cash_multiplier(*state, nat) > 1.25f);
	REQUIRE(military::army_overextension_manpower_multiplier(*state, nat) == Approx(1.0f));

	state->world.nation_set_active_regiments(nat, uint16_t(12)); // ratio = 1.20
	float high_cash_mult = military::army_overextension_cash_multiplier(*state, nat);
	REQUIRE(high_cash_mult > 2.0f);
	REQUIRE(high_cash_mult <= 2.5f);
	REQUIRE(military::army_overextension_manpower_multiplier(*state, nat) == Approx(1.35f));

	// Standing-army rotation drain reduces monthly gain by up to 40%
	state->world.pop_set_size(pop1, 100000.0f);
	state->world.pop_set_size(pop2, 500.0f);
	military::update_nation_manpower(*state, nat);
	REQUIRE(state->world.nation_get_monthly_manpower_gain(nat) == Approx(base_gain * 0.60f));

	// War exhaustion manpower penalty
	state->world.nation_set_war_exhaustion(nat, 50.0f);
	REQUIRE(military::war_exhaustion_manpower_multiplier(*state, nat) == Approx(0.575f));
	military::update_nation_manpower(*state, nat);
	REQUIRE(state->world.nation_get_monthly_manpower_gain(nat) == Approx(base_gain * 0.60f * 0.575f));
	state->world.nation_set_war_exhaustion(nat, 100.0f);
	REQUIRE(military::war_exhaustion_manpower_multiplier(*state, nat) == Approx(0.15f));
	state->world.nation_set_war_exhaustion(nat, 0.0f);

	// Over-force-limit upkeep, reinforcement, and desertion penalties
	state->world.nation_set_recruitable_regiments(nat, uint16_t(10));
	state->world.nation_set_active_regiments(nat, uint16_t(10)); // 100%
	REQUIRE(military::army_over_force_limit_upkeep_multiplier(*state, nat) == Approx(1.0f));
	REQUIRE(military::army_over_force_limit_reinforce_multiplier(*state, nat) == Approx(1.0f));
	REQUIRE(military::army_over_force_limit_desertion_rate(*state, nat) == Approx(0.0f));

	state->world.nation_set_active_regiments(nat, uint16_t(15)); // 150%
	REQUIRE(military::army_over_force_limit_upkeep_multiplier(*state, nat) == Approx(2.0f));
	REQUIRE(military::army_over_force_limit_reinforce_multiplier(*state, nat) < 0.85f);
	REQUIRE(military::army_over_force_limit_desertion_rate(*state, nat) > 0.01f);

	state->world.nation_set_active_regiments(nat, uint16_t(25)); // 250%
	REQUIRE(military::army_over_force_limit_upkeep_multiplier(*state, nat) == Approx(3.0f));
	REQUIRE(military::army_over_force_limit_reinforce_multiplier(*state, nat) == Approx(0.50f));
	REQUIRE(military::army_over_force_limit_desertion_rate(*state, nat) == Approx(0.05f));

	// Demographic drain floor safety (never drops pops below 100)
	auto tiny_nat = state->world.create_nation();
	auto tiny_prov = state->world.create_province();
	state->world.force_create_province_ownership(tiny_prov, tiny_nat);
	state->world.province_set_is_owner_core(tiny_prov, true);
	auto tiny_pop = state->world.create_pop();
	state->world.pop_set_poptype(tiny_pop, farmer_type);
	state->world.pop_set_size(tiny_pop, 120.0f);
	state->world.force_create_pop_location(tiny_pop, tiny_prov);
	military::apply_manpower_demographic_drain(*state, tiny_nat, 10000.0f);
	REQUIRE(state->world.pop_get_size(tiny_pop) == Approx(100.0f));
}

TEST_CASE("annexation conquest infamy and full occupation", "[misc_tests]") {
	std::unique_ptr<sys::state> state = std::make_unique<sys::state>();
	state->current_scene.game_in_progress = true;
	state->defines.infamy_demand_state = 10.0f;
	state->world.nation_resize_demographics(demographics::size(*state));
	state->world.state_instance_resize_demographics(demographics::size(*state));

	auto player = state->world.create_nation();
	state->world.nation_set_is_player_controlled(player, true);
	state->world.nation_set_is_civilized(player, true);

	auto ai_actor = state->world.create_nation();
	state->world.nation_set_is_player_controlled(ai_actor, false);
	state->world.nation_set_is_civilized(ai_actor, true);

	auto target_1s = state->world.create_nation();
	state->world.nation_set_is_civilized(target_1s, true);
	state->world.nation_set_owned_province_count(target_1s, uint16_t(1));
	state->world.nation_set_demographics(target_1s, demographics::total, 100000.0f);

	auto prov_a = state->world.create_province();
	state->world.force_create_province_ownership(prov_a, target_1s);
	state->world.force_create_province_control(prov_a, target_1s);
	REQUIRE(!military::is_nation_fully_occupied(*state, target_1s));

	state->world.province_set_nation_from_province_control(prov_a, player);
	REQUIRE(military::is_nation_fully_occupied(*state, target_1s));

	// Create 1 state on target_1s and 3 states on target_3s with same total pop
	auto si_1 = state->world.create_state_instance();
	state->world.force_create_state_ownership(si_1, target_1s);
	state->world.state_instance_set_demographics(si_1, demographics::total, 100000.0f);

	auto target_3s = state->world.create_nation();
	state->world.nation_set_is_civilized(target_3s, true);
	state->world.nation_set_owned_province_count(target_3s, uint16_t(3));
	state->world.nation_set_demographics(target_3s, demographics::total, 100000.0f);
	for(int i = 0; i < 3; ++i) {
		auto si = state->world.create_state_instance();
		state->world.force_create_state_ownership(si, target_3s);
		state->world.state_instance_set_demographics(si, demographics::total, 100000.0f / 3.0f);
	}

	auto conquest_cb = state->world.create_cb_type();
	state->world.cb_type_set_type_bits(conquest_cb, military::cb_flag::po_annex);
	state->world.cb_type_set_badboy_factor(conquest_cb, 2.2f);

	REQUIRE(military::is_conquest_annex_cb(*state, conquest_cb));
	REQUIRE(military::cb_conditions_satisfied(*state, player, target_3s, conquest_cb));
	REQUIRE(military::cb_instance_conditions_satisfied<false>(*state, player, target_3s, conquest_cb, dcon::state_definition_id{}, dcon::national_identity_id{}, dcon::nation_id{}));

	float infamy_1s = military::cb_infamy(*state, conquest_cb, target_1s);
	float infamy_3s = military::cb_infamy(*state, conquest_cb, target_3s);
	REQUIRE(infamy_3s > infamy_1s * 1.5f);
}

TEST_CASE("trade contracts fiscal desperation and factory machine parts", "[misc_tests]") {
	std::unique_ptr<sys::state> state = std::make_unique<sys::state>();
	state->current_scene.game_in_progress = true;
	state->current_date = sys::date{ 100 };

	// Create commodities: [0] money (economy::money(0)), [1] grain, [2] machine_parts, [3] small_arms
	auto cid_money = state->world.create_commodity();
	state->world.commodity_set_money_rgo(cid_money, true);
	auto cid_dummy = state->world.create_commodity();
	state->world.commodity_set_name(cid_dummy, state->add_key_win1252(std::string_view("grain")));
	state->world.commodity_set_cost(cid_dummy, 2.0f);

	auto cid_mp = state->world.create_commodity();
	state->world.commodity_set_name(cid_mp, state->add_key_win1252(std::string_view("machine_parts")));
	state->world.commodity_set_cost(cid_mp, 36.0f);

	auto cid_arms = state->world.create_commodity();
	state->world.commodity_set_name(cid_arms, state->add_key_win1252(std::string_view("small_arms")));
	state->world.commodity_set_cost(cid_arms, 37.0f);

	uint32_t csz = state->world.commodity_size();
	state->world.market_resize_supply(csz);
	state->world.market_resize_demand(csz);
	state->world.market_resize_price(csz);
	state->world.market_resize_government_stockpile(csz);
	state->world.nation_resize_total_stockpiles(csz);
	state->world.nation_resize_unlocked_commodities(csz);
	state->world.nation_resize_drawing_on_stockpiles(csz);

	REQUIRE(economy::is_machine_parts_commodity(*state, cid_mp));
	REQUIRE(!economy::is_machine_parts_commodity(*state, cid_arms));
	REQUIRE(economy::is_strategic_military_commodity(*state, cid_arms));
	REQUIRE(!economy::is_strategic_military_commodity(*state, cid_mp));

	// Create nations + provinces + states + markets
	auto buyer = state->world.create_nation();
	auto seller = state->world.create_nation();
	auto isolated_other = state->world.create_nation();
	state->world.nation_resize_is_at_war_with(state->world.nation_size());
	state->world.nation_resize_modifier_values(sys::national_mod_offsets::count);
	state->world.province_resize_modifier_values(sys::provincial_mod_offsets::count);

	state->world.nation_set_is_player_controlled(buyer, true);
	state->world.nation_set_is_player_controlled(seller, false);
	state->world.nation_set_is_player_controlled(isolated_other, false);
	state->world.nation_set_owned_province_count(buyer, uint16_t(1));
	state->world.nation_set_owned_province_count(seller, uint16_t(1));
	state->world.nation_set_owned_province_count(isolated_other, uint16_t(1));
	state->world.nation_set_modifier_values(buyer, sys::national_mod_offsets::factory_owner_cost, 1.0f);

	auto prov_buyer = state->world.create_province();
	auto si_buyer = state->world.create_state_instance();
	state->world.force_create_state_ownership(si_buyer, buyer);
	state->world.force_create_state_control(si_buyer, buyer);
	state->world.force_create_province_ownership(prov_buyer, buyer);
	state->world.province_set_state_membership(prov_buyer, si_buyer);
	auto m_buyer = state->world.create_market();
	state->world.force_create_local_market(m_buyer, si_buyer);

	auto si_seller = state->world.create_state_instance();
	state->world.force_create_state_ownership(si_seller, seller);
	state->world.force_create_state_control(si_seller, seller);
	auto m_seller = state->world.create_market();
	state->world.force_create_local_market(m_seller, si_seller);

	// 1) Basic factory (-50% machine_parts) vs non-starting factory (100% machine_parts)
	auto ft_basic = state->world.create_factory_type();
	state->world.factory_type_set_is_available_from_start(ft_basic, true);
	economy::commodity_set basic_cost{};
	basic_cost.commodity_type[0] = cid_mp;
	basic_cost.commodity_amounts[0] = 20.0f;
	basic_cost.commodity_type[1] = cid_dummy;
	basic_cost.commodity_amounts[1] = 10.0f;
	state->world.factory_type_set_construction_costs(ft_basic, basic_cost);

	auto ft_adv = state->world.create_factory_type();
	state->world.factory_type_set_is_available_from_start(ft_adv, false);
	state->world.factory_type_set_construction_costs(ft_adv, basic_cost);

	auto prov_buyer2 = state->world.create_province();
	state->world.force_create_province_ownership(prov_buyer2, buyer);
	state->world.province_set_state_membership(prov_buyer2, si_buyer);

	auto fc_basic = state->world.force_create_factory_construction(prov_buyer, buyer);
	state->world.factory_construction_set_type(fc_basic, ft_basic);

	auto fc_adv = state->world.force_create_factory_construction(prov_buyer2, buyer);
	state->world.factory_construction_set_type(fc_adv, ft_adv);

	auto actual_basic = economy::construction_get_actual_build_cost(*state, fc_basic);
	auto actual_adv = economy::construction_get_actual_build_cost(*state, fc_adv);
	REQUIRE(actual_adv.commodity_amounts[0] > 0.0f);
	REQUIRE(actual_basic.commodity_amounts[0] == Approx(actual_adv.commodity_amounts[0] * 0.5f));
	REQUIRE(actual_basic.commodity_amounts[1] == Approx(actual_adv.commodity_amounts[1]));

	// 2) Fiscal desperation evaluation on AI seller at 0.75x discounted price
	state->world.market_set_supply(m_seller, cid_arms, 50.0f);
	state->world.market_set_demand(m_seller, cid_arms, 10.0f);
	state->world.market_set_price(m_seller, cid_arms, 20.0f);
	state->world.market_set_price(m_buyer, cid_arms, 20.0f);

	auto rel_sb = state->world.force_create_diplomatic_relation(seller, buyer);
	state->world.diplomatic_relation_set_value(rel_sb, 0.0f);

	state->world.nation_set_treasury(seller, 100000.0f);
	state->world.nation_set_is_bankrupt(seller, false);
	state->world.nation_set_is_at_war(seller, false);
	auto fs_rich = economy::get_nation_fiscal_status(*state, seller);
	auto ev_rich = economy::evaluate_ai_trade_offer(*state, seller, buyer, cid_arms, 10.0f, 0.75f, true);
	REQUIRE(fs_rich.desperation < 0.1f);
	REQUIRE(ev_rich.fiscal_score <= 0.0f);

	state->world.nation_set_treasury(seller, 50.0f);
	state->world.nation_set_is_bankrupt(seller, true);
	state->world.nation_set_is_at_war(seller, true);
	auto fs_desp = economy::get_nation_fiscal_status(*state, seller);
	auto ev_desp = economy::evaluate_ai_trade_offer(*state, seller, buyer, cid_arms, 10.0f, 0.75f, true);
	REQUIRE(fs_desp.desperation >= 0.85f);
	REQUIRE(ev_desp.fiscal_score > 30.0f);
	REQUIRE(ev_desp.accepts);

	// 3) Strategic military supplier lock before & after bilateral contract
	state->world.diplomatic_relation_set_value(rel_sb, -50.0f);
	auto rel_ob = state->world.force_create_diplomatic_relation(isolated_other, buyer);
	state->world.diplomatic_relation_set_value(rel_ob, -50.0f);
	REQUIRE(!economy::find_accessible_military_supplier(*state, buyer, cid_arms, 5.0f));

	// Reset relation slightly positive so AI seller still needs fiscal desperation or accepts cleanly,
	// or test proposing at 1.25x while desperate
	state->world.diplomatic_relation_set_value(rel_sb, 10.0f);
	state->world.nation_set_treasury(buyer, 5000.0f);
	float buyer_before = state->world.nation_get_treasury(buyer);
	float seller_before = state->world.nation_get_treasury(seller);

	REQUIRE(command::can_propose_trade_contract(*state, buyer, seller, cid_arms, 10.0f, 1.00f, true));
	command::execute_propose_trade_contract(*state, buyer, seller, cid_arms, 10.0f, 1.00f, true);
	REQUIRE(economy::trade_contract_exists_between(*state, seller, buyer, cid_arms));

	// Now buyer has an accessible military supplier via the active contract!
	REQUIRE(economy::find_accessible_military_supplier(*state, buyer, cid_arms, 5.0f) == seller);

	// Daily transfer executes cash & stockpile exchange across consecutive days and accumulates total_delivered
	economy::update_trade_contracts_daily(*state);
	float buyer_after_d1 = state->world.nation_get_treasury(buyer);
	float seller_after_d1 = state->world.nation_get_treasury(seller);
	float stock_after_d1 = state->world.nation_get_total_stockpiles(buyer, cid_arms);
	REQUIRE(buyer_after_d1 < buyer_before);
	REQUIRE(seller_after_d1 > seller_before);
	REQUIRE(stock_after_d1 > 0.0f);

	float total_d1 = 0.0f;
	state->world.for_each_trade_contract([&](dcon::trade_contract_id id) {
		total_d1 = state->world.trade_contract_get_total_delivered(id);
	});
	REQUIRE(total_d1 == Approx(stock_after_d1));

	economy::update_trade_contracts_daily(*state);
	float total_d2 = 0.0f;
	state->world.for_each_trade_contract([&](dcon::trade_contract_id id) {
		total_d2 = state->world.trade_contract_get_total_delivered(id);
	});
	REQUIRE(total_d2 > total_d1);
	REQUIRE(state->world.nation_get_total_stockpiles(buyer, cid_arms) == Approx(total_d2));

	// War between buyer and seller automatically cancels contract
	state->world.nation_set_is_at_war_with(buyer, seller, true);
	state->world.nation_set_is_at_war_with(seller, buyer, true);
	economy::update_trade_contracts_daily(*state);
	REQUIRE(!economy::trade_contract_exists_between(*state, seller, buyer, cid_arms));

	// 4) One-time instant spot trade executes immediately without persisting a recurring contract and increases relations
	state->world.nation_set_is_at_war_with(buyer, seller, false);
	state->world.nation_set_is_at_war_with(seller, buyer, false);
	state->world.diplomatic_relation_set_value(rel_sb, 10.0f);
	float pre_spot_rel = state->world.diplomatic_relation_get_value(rel_sb);
	float pre_spot_buyer = state->world.nation_get_treasury(buyer);
	float pre_spot_seller = state->world.nation_get_treasury(seller);
	float pre_spot_stock = state->world.nation_get_total_stockpiles(buyer, cid_arms);
	REQUIRE(command::can_propose_trade_contract(*state, buyer, seller, cid_arms, 8.0f, 1.00f, true, true));
	command::execute_propose_trade_contract(*state, buyer, seller, cid_arms, 8.0f, 1.00f, true, true);
	REQUIRE(!economy::trade_contract_exists_between(*state, seller, buyer, cid_arms));
	REQUIRE(state->world.nation_get_treasury(buyer) < pre_spot_buyer);
	REQUIRE(state->world.nation_get_treasury(seller) > pre_spot_seller);
	REQUIRE(state->world.nation_get_total_stockpiles(buyer, cid_arms) == Approx(pre_spot_stock + 8.0f));
	REQUIRE(state->world.diplomatic_relation_get_value(rel_sb) > pre_spot_rel);

	// 5) Dynamic trade relation gain scales with quantity, generous price, and contract duration
	float rel_small = economy::compute_trade_relation_gain(*state, cid_arms, 5.0f, 20.0f, 1.00f, true, 0u, false);
	float rel_large = economy::compute_trade_relation_gain(*state, cid_arms, 30.0f, 20.0f, 1.00f, true, 0u, false);
	REQUIRE(rel_large > rel_small);

	float rel_cheap = economy::compute_trade_relation_gain(*state, cid_arms, 10.0f, 15.0f, 0.75f, true, 0u, false);
	float rel_generous = economy::compute_trade_relation_gain(*state, cid_arms, 10.0f, 30.0f, 1.50f, true, 0u, false);
	REQUIRE(rel_generous > rel_cheap);

	float rel_new = economy::compute_trade_relation_gain(*state, cid_arms, 10.0f, 20.0f, 1.00f, true, 10u, false);
	float rel_long = economy::compute_trade_relation_gain(*state, cid_arms, 10.0f, 20.0f, 1.00f, true, 1200u, false);
	REQUIRE(rel_long > rel_new * 1.5f);

	// 6) State stockpile -> domestic market bridge (only injects up to deficit when drawing_on_stockpiles is enabled)
	state->world.market_set_supply(m_buyer, cid_dummy, 10.0f);
	state->world.market_set_demand(m_buyer, cid_dummy, 20.0f);
	state->world.market_set_price(m_buyer, cid_dummy, 3.0f);
	economy::add_government_stockpile(*state, buyer, m_buyer, cid_dummy, 15.0f);
	float pre_rel_cash = state->world.nation_get_treasury(buyer);

	state->world.nation_set_drawing_on_stockpiles(buyer, cid_dummy, false);
	economy::release_stockpiles_to_domestic_markets(*state);
	REQUIRE(state->world.market_get_supply(m_buyer, cid_dummy) == Approx(10.0f));
	REQUIRE(state->world.nation_get_total_stockpiles(buyer, cid_dummy) == Approx(15.0f));

	state->world.nation_set_drawing_on_stockpiles(buyer, cid_dummy, true);
	economy::release_stockpiles_to_domestic_markets(*state);
	REQUIRE(state->world.market_get_supply(m_buyer, cid_dummy) == Approx(20.0f));
	REQUIRE(state->world.nation_get_total_stockpiles(buyer, cid_dummy) == Approx(5.0f));
	REQUIRE(state->world.nation_get_treasury(buyer) == Approx(pre_rel_cash + 30.0f));

	// 7) Cumulative daily seller export cap shared across multiple contracts
	state->world.nation_set_treasury(isolated_other, 5000.0f);
	auto c1 = state->world.create_trade_contract();
	state->world.trade_contract_set_seller(c1, seller);
	state->world.trade_contract_set_buyer(c1, buyer);
	state->world.trade_contract_set_proposer(c1, buyer);
	state->world.trade_contract_set_commodity(c1, cid_arms);
	state->world.trade_contract_set_amount(c1, 30.0f);
	state->world.trade_contract_set_price_multiplier(c1, 1.00f);
	state->world.trade_contract_set_created_date(c1, sys::date{ 10 });

	auto c2 = state->world.create_trade_contract();
	state->world.trade_contract_set_seller(c2, seller);
	state->world.trade_contract_set_buyer(c2, isolated_other);
	state->world.trade_contract_set_proposer(c2, isolated_other);
	state->world.trade_contract_set_commodity(c2, cid_arms);
	state->world.trade_contract_set_amount(c2, 30.0f);
	state->world.trade_contract_set_price_multiplier(c2, 1.00f);
	state->world.trade_contract_set_created_date(c2, sys::date{ 10 });

	state->world.market_set_supply(m_seller, cid_arms, 50.0f);
	state->world.market_set_demand(m_seller, cid_arms, 10.0f); // output_cap = 40.0
	state->world.nation_set_total_stockpiles(seller, cid_arms, 0.0f);
	state->world.market_set_government_stockpile(m_seller, cid_arms, 0.0f);
	economy::update_trade_contracts_daily(*state);
	float sum_delivered = state->world.trade_contract_get_last_delivered(c1) + state->world.trade_contract_get_last_delivered(c2);
	REQUIRE(sum_delivered == Approx(40.0f));
	state->world.delete_trade_contract(c1);
	state->world.delete_trade_contract(c2);

	// 8) Monthly AI review cancels old (60+ days) unfavorable 0.75x contract once AI recovers fiscally
	uint16_t monthly_day = 90;
	while(sys::date{ monthly_day }.to_ymd(state->start_date).day != 1) {
		++monthly_day;
	}
	state->current_date = sys::date{ monthly_day }; // day == 1 monthly tick, >= 90 days active
	state->world.nation_set_treasury(seller, 100000.0f);
	state->world.nation_set_is_bankrupt(seller, false);
	state->world.nation_set_is_at_war(seller, false);
	state->world.diplomatic_relation_set_value(rel_sb, -80.0f);
	auto c_bad = state->world.create_trade_contract();
	state->world.trade_contract_set_seller(c_bad, seller);
	state->world.trade_contract_set_buyer(c_bad, buyer);
	state->world.trade_contract_set_proposer(c_bad, buyer);
	state->world.trade_contract_set_commodity(c_bad, cid_arms);
	state->world.trade_contract_set_amount(c_bad, 10.0f);
	state->world.trade_contract_set_price_multiplier(c_bad, 0.75f);
	state->world.trade_contract_set_created_date(c_bad, sys::date{ 0 });
	REQUIRE(economy::trade_contract_exists_between(*state, seller, buyer, cid_arms));
	economy::update_trade_contracts_daily(*state);
	REQUIRE(!economy::trade_contract_exists_between(*state, seller, buyer, cid_arms));
}

TEST_CASE("dynamic peace resource tribute disarmament and warscore jingoism", "[misc_tests]") {
	std::unique_ptr<sys::state> state = std::make_unique<sys::state>();
	state->current_scene.game_in_progress = true;
	state->current_date = sys::date{ 100 };
	state->defines.reparations_years = 5.0f;
	state->defines.disarmament_army_hit = 0.0f;
	state->defines.wargoal_jingoism_requirement = 0.07f;
	state->defines.gw_wargoal_jingoism_requirement_mod = 0.5f;
	state->defines.max_warscore_from_battles = 60.0f;

	// Reserve index 0 for economy::money(0)
	auto cid_money = state->world.create_commodity();
	state->world.commodity_set_money_rgo(cid_money, true);
	auto cid_coal = state->world.create_commodity();
	state->world.commodity_set_name(cid_coal, state->add_key_win1252(std::string_view("coal")));
	state->world.commodity_set_cost(cid_coal, 2.3f);

	uint32_t csz = state->world.commodity_size();
	state->world.market_resize_supply(csz);
	state->world.market_resize_demand(csz);
	state->world.market_resize_price(csz);
	state->world.market_resize_government_stockpile(csz);
	state->world.nation_resize_total_stockpiles(csz);
	state->world.nation_resize_unlocked_commodities(csz);
	state->world.nation_resize_drawing_on_stockpiles(csz);

	auto winner = state->world.create_nation();
	auto loser = state->world.create_nation();
	auto nsz = state->world.nation_size();
	state->world.nation_resize_is_at_war_with(nsz);
	state->world.nation_resize_is_on_same_side_in_war_with(nsz);
	state->world.nation_resize_is_in_common_war_with(nsz);
	state->world.nation_resize_modifier_values(sys::national_mod_offsets::count);
	state->world.province_resize_modifier_values(sys::provincial_mod_offsets::count);
	state->world.province_resize_building_level(economy::max_building_types);

	state->world.nation_set_owned_province_count(winner, uint16_t(1));
	state->world.nation_set_owned_province_count(loser, uint16_t(1));
	state->world.nation_set_treasury(winner, 0.0f); // even with 0 cash, forced tribute delivers free!
	state->world.nation_set_treasury(loser, 500.0f);
	state->world.nation_set_military_spending(loser, int8_t(100));
	state->world.nation_set_war_exhaustion(loser, 0.0f);

	auto p_win = state->world.create_province();
	auto si_win = state->world.create_state_instance();
	state->world.force_create_state_ownership(si_win, winner);
	state->world.force_create_state_control(si_win, winner);
	state->world.force_create_province_ownership(p_win, winner);
	state->world.province_set_state_membership(p_win, si_win);
	state->world.nation_set_capital(winner, p_win);
	auto m_win = state->world.create_market();
	state->world.force_create_local_market(m_win, si_win);

	auto p_lose = state->world.create_province();
	auto si_lose = state->world.create_state_instance();
	state->world.force_create_state_ownership(si_lose, loser);
	state->world.force_create_state_control(si_lose, loser);
	state->world.force_create_province_ownership(p_lose, loser);
	state->world.province_set_state_membership(p_lose, si_lose);
	state->world.nation_set_capital(loser, p_lose);
	auto m_lose = state->world.create_market();
	state->world.force_create_local_market(m_lose, si_lose);

	state->world.market_set_supply(m_lose, cid_coal, 40.0f);
	state->world.market_set_demand(m_lose, cid_coal, 10.0f);
	state->world.market_set_price(m_lose, cid_coal, 2.5f);

	// 1) peace_offer cost includes +15 for resource tribute and +25 for dynamic disarmament
	auto war = state->world.create_war();
	state->world.war_set_primary_attacker(war, winner);
	state->world.war_set_primary_defender(war, loser);
	state->world.war_set_is_great(war, false);
	auto wp_win = state->world.force_create_war_participant(war, winner);
	state->world.war_participant_set_is_attacker(wp_win, true);
	auto wp_lose = state->world.force_create_war_participant(war, loser);
	state->world.war_participant_set_is_attacker(wp_lose, false);

	auto offer = state->world.create_peace_offer();
	state->world.peace_offer_set_nation_from_pending_peace_offer(offer, winner);
	state->world.peace_offer_set_target(offer, loser);
	state->world.peace_offer_set_war_from_war_settlement(offer, war);
	state->world.peace_offer_set_is_concession(offer, false);
	REQUIRE(military::cost_of_peace_offer(*state, offer) == 0);

	state->world.peace_offer_set_tribute_commodity(offer, cid_coal);
	REQUIRE(military::cost_of_peace_offer(*state, offer) == military::peace_cost_resource_tribute);

	state->world.peace_offer_set_demand_disarmament(offer, true);
	REQUIRE(military::cost_of_peace_offer(*state, offer) == military::peace_cost_resource_tribute + military::peace_cost_dynamic_disarmament);

	// 2) warscore-based jingoism relaxation
	state->world.war_set_attacker_battle_score(war, 10.0f);
	REQUIRE(military::effective_wargoal_jingoism_requirement(*state, war, winner, loser) == Approx(0.07f));
	state->world.war_set_attacker_battle_score(war, 25.0f);
	REQUIRE(military::effective_wargoal_jingoism_requirement(*state, war, winner, loser) == Approx(0.035f));
	state->world.war_set_attacker_battle_score(war, 37.5f);
	REQUIRE(military::effective_wargoal_jingoism_requirement(*state, war, winner, loser) == Approx(0.0175f));
	state->world.war_set_attacker_battle_score(war, 50.0f);
	REQUIRE(military::effective_wargoal_jingoism_requirement(*state, war, winner, loser) == Approx(0.0f));

	// 3) implement_peace_offer creates forced tribute + disarms loser manpower
	military::update_nation_manpower(*state, loser);
	float pre_max_mp = state->world.nation_get_max_manpower(loser);
	float pre_cur_mp = state->world.nation_get_manpower(loser);
	float pre_gain_mp = state->world.nation_get_monthly_manpower_gain(loser);

	military::implement_peace_offer(*state, offer);

	REQUIRE(military::is_nation_disarmed(*state, loser));
	REQUIRE(state->world.nation_get_manpower(loser) == Approx(pre_cur_mp * 0.50f));
	REQUIRE(state->world.nation_get_max_manpower(loser) == Approx(pre_max_mp * 0.50f));
	REQUIRE(state->world.nation_get_monthly_manpower_gain(loser) < pre_gain_mp * 0.50f);

	// Restore after disarmament expiration
	state->current_date = state->world.nation_get_disarmed_until(loser) + 1;
	REQUIRE(!military::is_nation_disarmed(*state, loser));
	military::update_nation_manpower(*state, loser);
	REQUIRE(state->world.nation_get_max_manpower(loser) == Approx(pre_max_mp));

	// Reset date to right after peace to verify forced tribute lifecycle
	state->current_date = sys::date{ 100 };
	dcon::trade_contract_id trib{};
	state->world.for_each_trade_contract([&](dcon::trade_contract_id id) {
		if(state->world.trade_contract_get_is_reparation(id)) {
			trib = id;
		}
	});
	REQUIRE(bool(trib));
	REQUIRE(state->world.trade_contract_get_seller(trib) == loser);
	REQUIRE(state->world.trade_contract_get_buyer(trib) == winner);
	REQUIRE(state->world.trade_contract_get_price_multiplier(trib) == Approx(0.0f));
	REQUIRE(state->world.trade_contract_get_amount(trib) == Approx(10.0f)); // 25% of 40.0

	// 4) Loser cannot cancel; winner can forgive; embargo does not break tribute; delivers free with 0 winner cash
	REQUIRE(!command::can_cancel_trade_contract(*state, loser, trib));
	REQUIRE(command::can_cancel_trade_contract(*state, winner, trib));

	auto urel = state->world.force_create_unilateral_relationship(loser, winner);
	state->world.unilateral_relationship_set_embargo(urel, true);
	state->world.nation_set_is_at_war_with(winner, loser, false);
	state->world.nation_set_is_at_war_with(loser, winner, false);

	economy::update_trade_contracts_daily(*state);
	REQUIRE(state->world.trade_contract_is_valid(trib));
	REQUIRE(state->world.nation_get_total_stockpiles(winner, cid_coal) == Approx(10.0f));
	REQUIRE(state->world.nation_get_treasury(winner) == Approx(0.0f));
	REQUIRE(state->world.nation_get_treasury(loser) == Approx(500.0f));

	// Auto-expires once current_date >= expires_date
	state->current_date = state->world.trade_contract_get_expires_date(trib);
	economy::update_trade_contracts_daily(*state);
	REQUIRE(!state->world.trade_contract_is_valid(trib));
}
