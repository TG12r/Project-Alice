#pragma once

#include "dcon_generated_ids.hpp"
#include "system_state_forward.hpp"
#include <vector>

namespace economy {

struct nation_commodity_balance {
	float production = 0.0f;
	float demand = 0.0f;
	float surplus = 0.0f;
	float stockpile = 0.0f;
	float avg_price = 0.0f;
};

struct fiscal_status {
	float desperation = 0.0f; // 0.0 (rich) to 1.0 (desperate / bankrupt)
	float treasury = 0.0f;
	float total_debt = 0.0f;
	bool is_at_war = false;
	bool is_bankrupt = false;
};

struct trade_offer_evaluation {
	bool accepts = false;
	float total_score = 0.0f;
	float relation_score = 0.0f;
	float supply_score = 0.0f;
	float price_score = 0.0f;
	float fiscal_score = 0.0f;
	bool blocked_by_war_or_embargo = false;
};

nation_commodity_balance get_nation_commodity_balance(sys::state const& state, dcon::nation_id n, dcon::commodity_id cid);
fiscal_status get_nation_fiscal_status(sys::state& state, dcon::nation_id n);

trade_offer_evaluation evaluate_ai_trade_offer(
	sys::state& state,
	dcon::nation_id ai_nation,
	dcon::nation_id other_nation,
	dcon::commodity_id cid,
	float amount,
	float price_multiplier,
	bool ai_is_selling
);

bool trade_contract_exists_between(
	sys::state const& state,
	dcon::nation_id seller,
	dcon::nation_id buyer,
	dcon::commodity_id cid
);

float compute_trade_relation_gain(
	sys::state const& state,
	dcon::commodity_id cid,
	float delivered_amount,
	float unit_price,
	float price_multiplier,
	bool proposer_is_buyer,
	uint32_t days_active,
	bool is_one_time
);

float execute_single_trade_delivery(
	sys::state& state,
	dcon::nation_id seller,
	dcon::nation_id buyer,
	dcon::commodity_id cid,
	float req_amount,
	float price_multiplier,
	bool is_one_time,
	bool proposer_is_buyer = true,
	float already_exported_today = 0.0f,
	bool is_reparation = false
);

float compute_reparation_tribute_amount(sys::state const& state, dcon::nation_id loser, dcon::commodity_id cid);
dcon::trade_contract_id create_reparation_trade_contract(sys::state& state, dcon::nation_id loser, dcon::nation_id winner, dcon::commodity_id cid, int32_t duration_days);
std::vector<dcon::commodity_id> get_top_produced_commodities(sys::state const& state, dcon::nation_id target, size_t max_count = 12);

void update_trade_contracts_daily(sys::state& state);
void release_stockpiles_to_domestic_markets(sys::state& state);
void generate_ai_trade_offers(sys::state& state);

bool is_strategic_military_commodity(sys::state const& state, dcon::commodity_id cid);
bool is_machine_parts_commodity(sys::state const& state, dcon::commodity_id cid);
dcon::nation_id find_accessible_military_supplier(sys::state& state, dcon::nation_id buyer, dcon::commodity_id cid, float needed);

} // namespace economy
