#include "economy_trade_contracts.hpp"
#include "economy.hpp"
#include "economy_stats.hpp"
#include "economy_trade_routes.hpp"
#include "military.hpp"
#include "nations.hpp"
#include "system_state.hpp"
#include "text.hpp"
#include "notifications.hpp"
#include "prng.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace economy {

static dcon::market_id get_nation_capital_market(sys::state const& state, dcon::nation_id n) {
	if(!n) {
		return dcon::market_id{};
	}
	auto cap = state.world.nation_get_capital(n);
	if(cap) {
		auto si = state.world.province_get_state_membership(cap);
		if(si) {
			auto m = state.world.state_instance_get_market_from_local_market(si);
			if(m) {
				return m;
			}
		}
	}
	for(auto so : state.world.nation_get_state_ownership(n)) {
		auto m = so.get_state().get_market_from_local_market();
		if(m) {
			return m;
		}
	}
	return dcon::market_id{};
}

static bool commodity_key_equals(sys::state const& state, dcon::commodity_id cid, std::string_view key) {
	if(!cid) {
		return false;
	}
	auto name_key = state.world.commodity_get_name(cid);
	if(!name_key) {
		return false;
	}
	auto sv = state.to_string_view(name_key);
	if(sv.size() != key.size()) {
		return false;
	}
	for(size_t i = 0; i < sv.size(); ++i) {
		char a = sv[i];
		char b = key[i];
		if(a >= 'A' && a <= 'Z') a = char(a - 'A' + 'a');
		if(b >= 'A' && b <= 'Z') b = char(b - 'A' + 'a');
		if(a != b) {
			return false;
		}
	}
	return true;
}

bool is_machine_parts_commodity(sys::state const& state, dcon::commodity_id cid) {
	return commodity_key_equals(state, cid, "machine_parts");
}

bool is_strategic_military_commodity(sys::state const& state, dcon::commodity_id cid) {
	return commodity_key_equals(state, cid, "small_arms")
		|| commodity_key_equals(state, cid, "artillery")
		|| commodity_key_equals(state, cid, "ammunition")
		|| commodity_key_equals(state, cid, "barrels")
		|| commodity_key_equals(state, cid, "tanks")
		|| commodity_key_equals(state, cid, "aeroplanes");
}

nation_commodity_balance get_nation_commodity_balance(sys::state const& state, dcon::nation_id n, dcon::commodity_id cid) {
	nation_commodity_balance bal{};
	if(!n || !cid) {
		return bal;
	}
	float price_sum = 0.0f;
	int32_t market_count = 0;
	bool has_market_supply = uint32_t(cid.index()) < state.world.market_get_supply_size();
	bool has_market_demand = uint32_t(cid.index()) < state.world.market_get_demand_size();
	bool has_market_price = uint32_t(cid.index()) < state.world.market_get_price_size();

	state.world.nation_for_each_state_ownership(n, [&](dcon::state_ownership_id soid) {
		auto si = state.world.state_ownership_get_state(soid);
		auto m = state.world.state_instance_get_market_from_local_market(si);
		if(m) {
			if(has_market_supply) {
				bal.production += state.world.market_get_supply(m, cid);
			}
			if(has_market_demand) {
				bal.demand += state.world.market_get_demand(m, cid);
			}
			if(has_market_price) {
				float p = state.world.market_get_price(m, cid);
				if(p > 0.0f) {
					price_sum += p;
					++market_count;
				}
			}
		}
	});
	bal.surplus = bal.production - bal.demand;
	if(uint32_t(cid.index()) < state.world.nation_get_total_stockpiles_size()) {
		bal.stockpile = state.world.nation_get_total_stockpiles(n, cid);
	}
	if(market_count > 0) {
		bal.avg_price = price_sum / float(market_count);
	} else {
		bal.avg_price = state.world.commodity_get_cost(cid);
	}
	if(bal.avg_price <= 0.0f) {
		bal.avg_price = std::max(1.0f, state.world.commodity_get_cost(cid));
	}
	return bal;
}

fiscal_status get_nation_fiscal_status(sys::state& state, dcon::nation_id n) {
	fiscal_status fs{};
	if(!n) {
		return fs;
	}
	fs.treasury = state.world.nation_get_treasury(n);
	fs.is_bankrupt = state.world.nation_get_is_bankrupt(n);
	fs.is_at_war = state.world.nation_get_is_at_war(n);
	fs.total_debt = nations::get_debt(state, n);

	float desp = 0.0f;
	if(fs.is_bankrupt) {
		desp += 0.60f;
	}
	if(fs.treasury < 500.0f) {
		desp += 0.35f;
	} else if(fs.treasury < 2500.0f) {
		desp += 0.18f;
	} else if(fs.treasury > 50000.0f) {
		desp -= 0.20f;
	}
	if(fs.total_debt > 0.0f) {
		desp += std::min(0.40f, (fs.total_debt / std::max(5000.0f, std::max(0.0f, fs.treasury) + 5000.0f)) * 0.40f);
	}
	if(fs.is_at_war) {
		desp += 0.15f;
	}
	fs.desperation = std::clamp(desp, 0.0f, 1.0f);
	return fs;
}

trade_offer_evaluation evaluate_ai_trade_offer(
	sys::state& state,
	dcon::nation_id ai_nation,
	dcon::nation_id other_nation,
	dcon::commodity_id cid,
	float amount,
	float price_multiplier,
	bool ai_is_selling
) {
	trade_offer_evaluation ev{};
	if(!ai_nation || !other_nation || !cid || ai_nation == other_nation || amount <= 0.0f) {
		return ev;
	}
	if(military::are_at_war(state, ai_nation, other_nation) || economy::embargo_exists(state, ai_nation, other_nation).combined) {
		ev.blocked_by_war_or_embargo = true;
		ev.total_score = -999.0f;
		ev.accepts = false;
		return ev;
	}

	auto rel_id = state.world.get_diplomatic_relation_by_diplomatic_pair(ai_nation, other_nation);
	float rel = rel_id ? state.world.diplomatic_relation_get_value(rel_id) : 0.0f;
	float ally_bonus = 0.0f;
	if(nations::are_allied(state, ai_nation, other_nation)) {
		ally_bonus += 25.0f;
	} else {
		auto s_ai = state.world.nation_get_in_sphere_of(ai_nation);
		auto s_other = state.world.nation_get_in_sphere_of(other_nation);
		if(s_ai == other_nation || s_other == ai_nation || (s_ai && s_ai == s_other)) {
			ally_bonus += 15.0f;
		}
	}
	ev.relation_score = rel * 0.25f + ally_bonus;

	auto fs = get_nation_fiscal_status(state, ai_nation);
	auto bal = get_nation_commodity_balance(state, ai_nation, cid);

	if(ai_is_selling) {
		if(bal.production <= 0.01f && bal.stockpile < amount) {
			ev.supply_score = -100.0f;
		} else if(bal.surplus >= amount) {
			ev.supply_score = 25.0f;
		} else if(bal.surplus > 0.0f) {
			ev.supply_score = 10.0f;
		} else {
			ev.supply_score = -20.0f;
		}

		ev.price_score = (price_multiplier - 1.0f) * 100.0f;

		if(fs.desperation >= 0.20f) {
			ev.fiscal_score = fs.desperation * 45.0f;
		} else if(fs.treasury > 50000.0f && price_multiplier < 1.0f) {
			ev.fiscal_score = -15.0f;
		}
	} else {
		float deficit = std::max(0.0f, bal.demand - bal.production);
		if(deficit >= amount * 0.5f) {
			ev.supply_score = 30.0f;
		} else if(deficit > 0.1f) {
			ev.supply_score = 12.0f;
		} else {
			ev.supply_score = -35.0f;
		}

		ev.price_score = (1.0f - price_multiplier) * 100.0f;

		if(fs.desperation >= 0.20f && price_multiplier >= 1.0f) {
			ev.fiscal_score = -(fs.desperation * 45.0f);
		} else if(fs.treasury > 30000.0f && deficit > 0.5f) {
			ev.fiscal_score = 15.0f;
		}
	}

	ev.total_score = ev.relation_score + ev.supply_score + ev.price_score + ev.fiscal_score;
	ev.accepts = (ev.total_score >= 10.0f);
	return ev;
}

bool trade_contract_exists_between(
	sys::state const& state,
	dcon::nation_id seller,
	dcon::nation_id buyer,
	dcon::commodity_id cid
) {
	bool found = false;
	state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
		if(!state.world.trade_contract_get_is_one_time(id)
		&& state.world.trade_contract_get_seller(id) == seller
		&& state.world.trade_contract_get_buyer(id) == buyer
		&& state.world.trade_contract_get_commodity(id) == cid) {
			found = true;
		}
	});
	return found;
}

float compute_trade_relation_gain(
	sys::state const& state,
	dcon::commodity_id cid,
	float delivered_amount,
	float unit_price,
	float price_multiplier,
	bool proposer_is_buyer,
	uint32_t days_active,
	bool is_one_time
) {
	float cash_value = delivered_amount * std::max(0.1f, unit_price);
	if(delivered_amount <= 0.01f || cash_value < (is_one_time ? 5.0f : 1.0f)) {
		return 0.0f;
	}

	float favor = proposer_is_buyer ? (price_multiplier - 1.0f) : (1.0f - price_multiplier);
	float price_factor = std::clamp(1.0f + favor * 1.4f, 0.50f, 1.80f);
	float strategic_factor = is_strategic_military_commodity(state, cid) ? 1.20f : 1.0f;

	if(is_one_time) {
		float base = std::log1p(cash_value / 80.0f) * 1.4f;
		return std::clamp(base * price_factor * strategic_factor, 0.1f, 8.0f);
	}

	float base = std::clamp(0.6f + std::log1p(cash_value / 60.0f) * 1.1f, 0.5f, 4.5f);
	float duration_factor = 1.00f;
	if(days_active >= 1095u) {
		duration_factor = 2.00f;
	} else if(days_active >= 365u) {
		duration_factor = 1.35f + (float(days_active - 365u) / 730.0f) * 0.40f;
	} else if(days_active >= 90u) {
		duration_factor = 1.00f + (float(days_active - 90u) / 275.0f) * 0.35f;
	}
	return std::clamp(base * price_factor * duration_factor * strategic_factor, 0.5f, 10.0f);
}

static float consume_nation_government_stockpile(
	sys::state& state,
	dcon::nation_id nation,
	dcon::market_id preferred_market,
	dcon::commodity_id cid,
	float needed
) {
	if(needed <= 0.001f || !nation || !cid || uint32_t(cid.index()) >= state.world.market_get_government_stockpile_size()) {
		return 0.0f;
	}
	float taken = 0.0f;
	if(preferred_market) {
		float local = state.world.market_get_government_stockpile(preferred_market, cid);
		if(local > 0.0001f) {
			float t = std::min(needed - taken, local);
			subtract_government_stockpile(state, nation, preferred_market, cid, t);
			taken += t;
		}
	}
	if(taken + 0.001f < needed) {
		static std::vector<dcon::market_id> other_markets;
		other_markets.clear();
		state.world.nation_for_each_state_control(nation, [&](dcon::state_control_id sc) {
			auto si = state.world.state_control_get_state(sc);
			auto m = state.world.state_instance_get_market_from_local_market(si);
			if(m && m != preferred_market && state.world.market_get_government_stockpile(m, cid) > 0.0001f) {
				other_markets.push_back(m);
			}
		});
		for(auto m : other_markets) {
			if(taken + 0.0001f >= needed) {
				break;
			}
			float local = state.world.market_get_government_stockpile(m, cid);
			if(local > 0.0001f) {
				float t = std::min(needed - taken, local);
				subtract_government_stockpile(state, nation, m, cid, t);
				taken += t;
			}
		}
	}
	return taken;
}

float execute_single_trade_delivery(
	sys::state& state,
	dcon::nation_id seller,
	dcon::nation_id buyer,
	dcon::commodity_id cid,
	float req_amount,
	float price_multiplier,
	bool is_one_time,
	bool proposer_is_buyer,
	float already_exported_today,
	bool is_reparation
) {
	if(!seller || !buyer || !cid || seller == buyer || req_amount <= 0.0f) {
		return 0.0f;
	}
	if(state.world.nation_get_owned_province_count(seller) == 0 || state.world.nation_get_owned_province_count(buyer) == 0) {
		return 0.0f;
	}
	if(military::are_at_war(state, seller, buyer) || (!is_reparation && economy::embargo_exists(state, seller, buyer).combined)) {
		return 0.0f;
	}

	float mult = is_reparation ? 0.0f : std::clamp(price_multiplier, 0.5f, 2.0f);
	auto seller_bal = get_nation_commodity_balance(state, seller, cid);
	float output_cap = is_one_time
		? std::max(seller_bal.surplus * 2.0f, seller_bal.production)
		: std::max(seller_bal.surplus, seller_bal.production * 0.35f);
	float effective_output_cap = std::max(0.0f, output_cap - std::max(0.0f, already_exported_today));
	float max_deliverable = std::min(req_amount, std::max(0.0f, effective_output_cap + seller_bal.stockpile));

	float delivered = max_deliverable;
	float unit_price = 0.0f;
	if(!is_reparation) {
		unit_price = seller_bal.avg_price * mult;
		if(unit_price <= 0.0f) {
			unit_price = 1.0f;
		}
		float buyer_treasury = state.world.nation_get_treasury(buyer);
		if(buyer_treasury <= 0.0f) {
			return 0.0f;
		}
		float max_affordable = buyer_treasury / unit_price;
		delivered = std::min(max_deliverable, max_affordable);
	}
	if(delivered <= 0.001f) {
		return 0.0f;
	}

	if(!is_reparation) {
		float total_cash = delivered * unit_price;
		state.world.nation_set_treasury(buyer, state.world.nation_get_treasury(buyer) - total_cash);
		state.world.nation_set_treasury(seller, state.world.nation_get_treasury(seller) + total_cash);
	}

	auto buyer_market = get_nation_capital_market(state, buyer);
	if(buyer_market && uint32_t(cid.index()) < state.world.market_get_government_stockpile_size()) {
		add_government_stockpile(state, buyer, buyer_market, cid, delivered);
	}

	float from_stockpile = std::max(0.0f, delivered - effective_output_cap);
	if(from_stockpile > 0.0f) {
		auto seller_market = get_nation_capital_market(state, seller);
		consume_nation_government_stockpile(state, seller, seller_market, cid, from_stockpile);
	}

	if(is_one_time && !is_reparation) {
		float gain = compute_trade_relation_gain(state, cid, delivered, unit_price, mult, proposer_is_buyer, 0u, true);
		auto rel_id = state.world.get_diplomatic_relation_by_diplomatic_pair(seller, buyer);
		float cur_rel = rel_id ? state.world.diplomatic_relation_get_value(rel_id) : 0.0f;
		if(cur_rel < 175.0f && gain > 0.0f) {
			nations::adjust_relationship(state, seller, buyer, std::min(gain, 175.0f - cur_rel));
		}
	}

	return delivered;
}

float compute_reparation_tribute_amount(sys::state const& state, dcon::nation_id loser, dcon::commodity_id cid) {
	if(!loser || !cid || state.world.commodity_get_money_rgo(cid)) {
		return 0.0f;
	}
	auto bal = get_nation_commodity_balance(state, loser, cid);
	if(bal.production <= 0.05f && bal.stockpile <= 0.05f) {
		return 0.0f;
	}
	return std::clamp(bal.production * 0.25f, 2.0f, 40.0f);
}

dcon::trade_contract_id create_reparation_trade_contract(sys::state& state, dcon::nation_id loser, dcon::nation_id winner, dcon::commodity_id cid, int32_t duration_days) {
	if(!loser || !winner || !cid || loser == winner) {
		return dcon::trade_contract_id{};
	}
	float amt = compute_reparation_tribute_amount(state, loser, cid);
	if(amt <= 0.0f) {
		return dcon::trade_contract_id{};
	}
	auto tc = state.world.create_trade_contract();
	state.world.trade_contract_set_seller(tc, loser);
	state.world.trade_contract_set_buyer(tc, winner);
	state.world.trade_contract_set_proposer(tc, winner);
	state.world.trade_contract_set_commodity(tc, cid);
	state.world.trade_contract_set_amount(tc, amt);
	state.world.trade_contract_set_price_multiplier(tc, 0.0f);
	state.world.trade_contract_set_created_date(tc, state.current_date);
	state.world.trade_contract_set_expires_date(tc, state.current_date + std::max<int32_t>(30, duration_days));
	state.world.trade_contract_set_last_delivered(tc, 0.0f);
	state.world.trade_contract_set_total_delivered(tc, 0.0f);
	state.world.trade_contract_set_is_pending(tc, false);
	state.world.trade_contract_set_is_one_time(tc, false);
	state.world.trade_contract_set_is_reparation(tc, true);
	return tc;
}

std::vector<dcon::commodity_id> get_top_produced_commodities(sys::state const& state, dcon::nation_id target, size_t max_count) {
	std::vector<dcon::commodity_id> out;
	if(!target || max_count == 0) {
		return out;
	}
	struct cand {
		dcon::commodity_id cid{};
		float production = 0.0f;
	};
	std::vector<cand> cands;
	uint32_t num_commodities = state.world.commodity_size();
	for(uint32_t ci = 1; ci < num_commodities; ++ci) {
		dcon::commodity_id cid{ dcon::commodity_id::value_base_t(ci) };
		if(state.world.commodity_get_money_rgo(cid)) {
			continue;
		}
		auto bal = get_nation_commodity_balance(state, target, cid);
		if(bal.production > 0.05f || bal.stockpile > 0.05f) {
			cands.push_back({ cid, bal.production });
		}
	}
	std::sort(cands.begin(), cands.end(), [](cand const& a, cand const& b) {
		if(std::abs(a.production - b.production) > 0.001f) {
			return a.production > b.production;
		}
		return a.cid.index() < b.cid.index();
	});
	size_t n = std::min(max_count, cands.size());
	out.reserve(n);
	for(size_t i = 0; i < n; ++i) {
		out.push_back(cands[i].cid);
	}
	return out;
}

void update_trade_contracts_daily(sys::state& state) {
	static std::vector<dcon::trade_contract_id> to_delete;
	static std::unordered_map<uint64_t, float> exported_today;
	to_delete.clear();
	exported_today.clear();

	bool is_monthly_tick = state.current_date.to_ymd(state.start_date).day == 1;

	state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
		dcon::nation_id seller = state.world.trade_contract_get_seller(id);
		dcon::nation_id buyer = state.world.trade_contract_get_buyer(id);
		dcon::commodity_id cid = state.world.trade_contract_get_commodity(id);
		if(!seller || !buyer || !cid
		|| state.world.nation_get_owned_province_count(seller) == 0
		|| state.world.nation_get_owned_province_count(buyer) == 0) {
			to_delete.push_back(id);
			return;
		}

		if(state.world.trade_contract_get_is_pending(id)) {
			if(state.current_date.value > state.world.trade_contract_get_created_date(id).value + 60) {
				to_delete.push_back(id);
			}
			return;
		}

		bool is_rep = state.world.trade_contract_get_is_reparation(id);
		auto exp = state.world.trade_contract_get_expires_date(id);
		if(is_rep && exp && state.current_date >= exp) {
			to_delete.push_back(id);
			return;
		}

		if(military::are_at_war(state, seller, buyer) || (!is_rep && economy::embargo_exists(state, seller, buyer).combined)) {
			to_delete.push_back(id);
			return;
		}

		if(state.world.trade_contract_get_is_one_time(id)) {
			to_delete.push_back(id);
			return;
		}

		float req_amount = state.world.trade_contract_get_amount(id);
		float mult = is_rep ? 0.0f : std::clamp(state.world.trade_contract_get_price_multiplier(id), 0.5f, 2.0f);
		uint32_t created = state.world.trade_contract_get_created_date(id).value;
		uint32_t days_active = (state.current_date.value > created) ? (state.current_date.value - created) : 0u;

		// Monthly AI review: recovered or burdened AI cancels clearly unfavorable contracts after 60+ days (never reparations)
		if(!is_rep && is_monthly_tick && days_active >= 60u) {
			if(!state.world.nation_get_is_player_controlled(seller)) {
				auto ev = evaluate_ai_trade_offer(state, seller, buyer, cid, req_amount, mult, true);
				if(ev.total_score < -15.0f) {
					to_delete.push_back(id);
					return;
				}
			}
			if(!state.world.nation_get_is_player_controlled(buyer)) {
				auto ev = evaluate_ai_trade_offer(state, buyer, seller, cid, req_amount, mult, false);
				if(ev.total_score < -15.0f) {
					to_delete.push_back(id);
					return;
				}
			}
		}

		bool proposer_is_buyer = (state.world.trade_contract_get_proposer(id) == buyer);
		uint64_t export_key = (uint64_t(seller.index()) << 16) | uint64_t(cid.index());
		float already_exported = exported_today[export_key];
		float delivered = execute_single_trade_delivery(state, seller, buyer, cid, req_amount, mult, false, proposer_is_buyer, already_exported, is_rep);
		exported_today[export_key] = already_exported + delivered;
		state.world.trade_contract_set_last_delivered(id, delivered);
		if(delivered > 0.001f) {
			state.world.trade_contract_set_total_delivered(id, state.world.trade_contract_get_total_delivered(id) + delivered);
			if(!is_rep && is_monthly_tick && delivered > 0.1f) {
				auto s_bal = get_nation_commodity_balance(state, seller, cid);
				float unit_price = std::max(1.0f, s_bal.avg_price * mult);
				float gain = compute_trade_relation_gain(state, cid, delivered, unit_price, mult, proposer_is_buyer, days_active, false);
				auto rel_id = state.world.get_diplomatic_relation_by_diplomatic_pair(seller, buyer);
				float cur_rel = rel_id ? state.world.diplomatic_relation_get_value(rel_id) : 0.0f;
				if(cur_rel < 175.0f && gain > 0.0f) {
					nations::adjust_relationship(state, seller, buyer, std::min(gain, 175.0f - cur_rel));
				}
			}
		}
	});

	for(auto id : to_delete) {
		state.world.delete_trade_contract(id);
	}
}

void release_stockpiles_to_domestic_markets(sys::state& state) {
	uint32_t num_commodities = state.world.commodity_size();
	if(num_commodities <= 1
	|| state.world.market_get_supply_size() < num_commodities
	|| state.world.market_get_demand_size() < num_commodities
	|| state.world.market_get_government_stockpile_size() < num_commodities
	|| state.world.nation_get_total_stockpiles_size() < num_commodities
	|| state.world.nation_get_drawing_on_stockpiles_size() < num_commodities) {
		return;
	}

	struct deficit_market {
		dcon::market_id market{};
		float deficit = 0.0f;
	};
	static std::vector<deficit_market> deficits;

	state.world.for_each_nation([&](dcon::nation_id n) {
		if(state.world.nation_get_owned_province_count(n) == 0) {
			return;
		}
		float total_revenue = 0.0f;
		auto cap_market = get_nation_capital_market(state, n);

		for(uint32_t ci = 1; ci < num_commodities; ++ci) {
			dcon::commodity_id cid{ dcon::commodity_id::value_base_t(ci) };
			if(state.world.commodity_get_money_rgo(cid)) {
				continue;
			}
			if(!state.world.nation_get_drawing_on_stockpiles(n, cid)) {
				continue;
			}
			float avail_stock = state.world.nation_get_total_stockpiles(n, cid);
			if(avail_stock <= 0.001f) {
				continue;
			}

			deficits.clear();
			float total_deficit = 0.0f;
			state.world.nation_for_each_state_control(n, [&](dcon::state_control_id sc) {
				auto si = state.world.state_control_get_state(sc);
				auto m = state.world.state_instance_get_market_from_local_market(si);
				if(!m) {
					return;
				}
				float sup = state.world.market_get_supply(m, cid);
				float dem = state.world.market_get_demand(m, cid);
				float def = dem - sup;
				if(def > 0.001f) {
					deficits.push_back({ m, def });
					total_deficit += def;
				}
			});

			if(total_deficit <= 0.001f) {
				continue;
			}

			float scale = std::min(1.0f, avail_stock / total_deficit);
			for(auto const& dm : deficits) {
				float want = dm.deficit * scale;
				if(want <= 0.001f) {
					continue;
				}
				dcon::market_id pref = (state.world.market_get_government_stockpile(dm.market, cid) > 0.0001f)
					? dm.market
					: cap_market;
				float taken = consume_nation_government_stockpile(state, n, pref, cid, want);
				if(taken > 0.0001f) {
					state.world.market_set_supply(dm.market, cid, state.world.market_get_supply(dm.market, cid) + taken);
					float price = state.world.market_get_price(dm.market, cid);
					if(price <= 0.0f) {
						price = state.world.commodity_get_cost(cid);
					}
					total_revenue += taken * std::max(0.01f, price);
				}
			}
		}

		if(total_revenue > 0.0f) {
			state.world.nation_set_treasury(n, state.world.nation_get_treasury(n) + total_revenue);
		}
	});
}

void generate_ai_trade_offers(sys::state& state) {
	uint32_t num_commodities = state.world.commodity_size();
	if(num_commodities <= 1) {
		return;
	}

	state.world.for_each_nation([&](dcon::nation_id player) {
		if(!state.world.nation_get_is_player_controlled(player) || state.world.nation_get_owned_province_count(player) == 0) {
			return;
		}

		int32_t pending_for_player = 0;
		state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
			if(state.world.trade_contract_get_is_pending(id)
			&& state.world.trade_contract_get_proposer(id) != player
			&& (state.world.trade_contract_get_buyer(id) == player || state.world.trade_contract_get_seller(id) == player)) {
				++pending_for_player;
			}
		});
		if(pending_for_player >= 6) {
			return;
		}

		dcon::nation_id best_ai{};
		dcon::commodity_id best_cid{};
		bool best_ai_is_selling = true;
		float best_amount = 10.0f;
		float best_mult = 1.0f;
		float best_urgency = -1.0f;

		uint32_t seed = uint32_t(state.current_date.value) ^ uint32_t(player.index() * 37);
		uint32_t sample_offset = rng::reduce(uint32_t(rng::get_random(state, seed)), num_commodities - 1) + 1;

		for(uint32_t step = 0; step < std::min<uint32_t>(8, num_commodities - 1); ++step) {
			dcon::commodity_id cid{ dcon::commodity_id::value_base_t(1 + ((sample_offset + step - 1) % (num_commodities - 1))) };
			if(!state.world.commodity_get_is_available_from_start(cid) && !state.world.nation_get_unlocked_commodities(player, cid)) {
				continue;
			}
			auto p_bal = get_nation_commodity_balance(state, player, cid);
			float p_deficit = p_bal.demand - p_bal.production;

			for(auto ai : state.world.in_nation) {
				if(ai.id == player || ai.get_is_player_controlled() || ai.get_owned_province_count() == 0) {
					continue;
				}
				if(military::are_at_war(state, ai.id, player) || economy::embargo_exists(state, ai.id, player).combined) {
					continue;
				}
				auto rel_id = state.world.get_diplomatic_relation_by_diplomatic_pair(ai.id, player);
				float rel = rel_id ? state.world.diplomatic_relation_get_value(rel_id) : 0.0f;
				if(rel < -50.0f) {
					continue;
				}

				auto fs = get_nation_fiscal_status(state, ai.id);
				auto ai_bal = get_nation_commodity_balance(state, ai.id, cid);

				// Case A: AI sells its surplus to player who needs it (especially if AI needs cash!)
				if(p_deficit > 2.0f && ai_bal.surplus > 3.0f && !trade_contract_exists_between(state, ai.id, player, cid)) {
					float amt = std::clamp(std::floor(std::min(p_deficit, ai_bal.surplus) * 0.5f), 5.0f, 25.0f);
					float mult = (fs.desperation > 0.55f) ? 0.75f : (fs.desperation > 0.25f ? 1.00f : 1.25f);
					float urgency = ai_bal.surplus * 0.5f + fs.desperation * 40.0f + std::max(0.0f, rel) * 0.1f;
					if(urgency > best_urgency) {
						best_urgency = urgency;
						best_ai = ai.id;
						best_cid = cid;
						best_ai_is_selling = true;
						best_amount = amt;
						best_mult = mult;
					}
				}

				// Case B: AI wants to buy player's surplus
				float ai_deficit = ai_bal.demand - ai_bal.production;
				if(p_bal.surplus > 3.0f && ai_deficit > 2.0f && fs.desperation < 0.65f && !trade_contract_exists_between(state, player, ai.id, cid)) {
					float amt = std::clamp(std::floor(std::min(p_bal.surplus, ai_deficit) * 0.5f), 5.0f, 25.0f);
					float mult = (fs.treasury > 20000.0f || ai_deficit > 15.0f) ? 1.25f : 1.00f;
					float urgency = ai_deficit * 0.5f + (fs.treasury > 15000.0f ? 20.0f : 5.0f) + std::max(0.0f, rel) * 0.1f;
					if(urgency > best_urgency) {
						best_urgency = urgency;
						best_ai = ai.id;
						best_cid = cid;
						best_ai_is_selling = false;
						best_amount = amt;
						best_mult = mult;
					}
				}
			}
		}

		if(best_ai && best_cid) {
			auto tc = state.world.create_trade_contract();
			state.world.trade_contract_set_seller(tc, best_ai_is_selling ? best_ai : player);
			state.world.trade_contract_set_buyer(tc, best_ai_is_selling ? player : best_ai);
			state.world.trade_contract_set_proposer(tc, best_ai);
			state.world.trade_contract_set_commodity(tc, best_cid);
			state.world.trade_contract_set_amount(tc, best_amount);
			state.world.trade_contract_set_price_multiplier(tc, best_mult);
			state.world.trade_contract_set_created_date(tc, state.current_date);
			state.world.trade_contract_set_last_delivered(tc, 0.0f);
			state.world.trade_contract_set_is_pending(tc, true);
		}
	});
}

dcon::nation_id find_accessible_military_supplier(sys::state& state, dcon::nation_id buyer, dcon::commodity_id cid, float needed) {
	if(!buyer || !cid) {
		return dcon::nation_id{};
	}
	auto buyer_bal = get_nation_commodity_balance(state, buyer, cid);
	if(buyer_bal.production >= 0.05f || buyer_bal.stockpile >= std::max(0.1f, needed)) {
		return buyer;
	}

	dcon::nation_id contract_seller{};
	state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
		if(contract_seller) {
			return;
		}
		if(!state.world.trade_contract_get_is_pending(id)
		&& state.world.trade_contract_get_buyer(id) == buyer
		&& state.world.trade_contract_get_commodity(id) == cid) {
			auto s = state.world.trade_contract_get_seller(id);
			if(s && !military::are_at_war(state, s, buyer) && !economy::embargo_exists(state, s, buyer).combined) {
				auto s_bal = get_nation_commodity_balance(state, s, cid);
				if(state.world.trade_contract_get_last_delivered(id) > 0.0f || s_bal.production > 0.0f || s_bal.stockpile > 0.0f) {
					contract_seller = s;
				}
			}
		}
	});
	if(contract_seller) {
		return contract_seller;
	}

	dcon::nation_id open_seller{};
	float best_surplus = 0.0f;
	for(auto other : state.world.in_nation) {
		if(other.id == buyer || other.get_owned_province_count() == 0) {
			continue;
		}
		if(military::are_at_war(state, other.id, buyer) || economy::embargo_exists(state, other.id, buyer).combined) {
			continue;
		}
		auto rel_id = state.world.get_diplomatic_relation_by_diplomatic_pair(other.id, buyer);
		float rel = rel_id ? state.world.diplomatic_relation_get_value(rel_id) : 0.0f;
		if(rel < 0.0f) {
			continue;
		}
		auto bal = get_nation_commodity_balance(state, other.id, cid);
		if(bal.surplus >= 0.5f || (bal.production >= 2.0f && bal.surplus > 0.0f)) {
			float score = bal.surplus + rel * 0.05f;
			if(score > best_surplus) {
				best_surplus = score;
				open_seller = other.id;
			}
		}
	}
	return open_seller;
}

} // namespace economy
