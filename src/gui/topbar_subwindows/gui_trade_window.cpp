#include "gui_trade_window.hpp"
#include "dcon_generated_ids.hpp"
#include "economy.hpp"
#include "economy_stats.hpp"
#include "economy_production.hpp"
#include "economy_constants.hpp"
#include "economy_trade_contracts.hpp"
#include "economy_trade_routes.hpp"
#include "alice_ui.hpp"
#include "commands.hpp"
#include "military.hpp"
#include "nations.hpp"
#include "gui_common_elements.hpp"
#include "gui_element_types.hpp"
#include "widgets/table.hpp"
#include "gui_listbox_templates.hpp"
#include "gui_piechart_templates.hpp"
#include "gui_templates.hpp"

namespace ui {

struct trade_details_select_commodity {
	dcon::commodity_id commodity_id{};
};
struct trade_details_open_window {
	dcon::commodity_id commodity_id{};
};
struct signal_global_table {};
struct signal_nation_table {};
struct signal_trade_good_table {};
struct signal_trade_good_markets_table {};
struct signal_contracts_table {};
struct signal_offers_table {};
struct signal_open_deal_popup {
	dcon::commodity_id cid{};
	bool is_buy = true;
};
struct signal_open_dashboard {};
struct deal_popup_params {
	dcon::commodity_id cid{};
	bool is_buy = true;
	float amount = 10.0f;
	float price_multiplier = 1.0f;
};

static std::string fmt_num1(float v) {
	char buf[48];
	std::snprintf(buf, sizeof(buf), "%.1f", double(v));
	return std::string(buf);
}

static std::string fmt_mult(float v) {
	char buf[32];
	std::snprintf(buf, sizeof(buf), "%.2fx", double(v));
	return std::string(buf);
}

static std::string get_nation_display_name(sys::state& state, dcon::nation_id n) {
	if(!n) {
		return "Desconocido";
	}
	return text::produce_simple_string(state, text::get_name(state, n));
}

static void add_raw_tooltip_line(sys::state& state, text::columnar_layout& contents, std::string_view str, text::text_color col = text::text_color::white) {
	auto box = text::open_layout_box(contents, 0);
	text::add_to_layout_box(state, contents, box, str, col);
	text::close_layout_box(contents, box);
}

class commodity_stockpile_indicator : public image_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		if(state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com)) {
			if(state.world.nation_get_total_stockpiles(state.local_player_nation, com) > 0)
				frame = 2;
			else
				frame = 0;
		} else if(state.world.nation_get_total_stockpiles(state.local_player_nation, com) < state.world.nation_get_stockpile_targets(state.local_player_nation, com)) {
			frame = 1;
		} else {
			frame = 0;
		}
	}

	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		if(state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com)) {
			return tooltip_behavior::variable_tooltip;
		} else if(state.world.nation_get_total_stockpiles(state.local_player_nation, com) < state.world.nation_get_stockpile_targets(state.local_player_nation, com)) {
			return tooltip_behavior::variable_tooltip;
		} else {
			return tooltip_behavior::no_tooltip;
		}

	}

	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		if(state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com)) {
			if(state.world.nation_get_total_stockpiles(state.local_player_nation, com) > 0)
				text::add_line(state, contents, "trade_setting_drawing");
		} else if(state.world.nation_get_total_stockpiles(state.local_player_nation, com) < state.world.nation_get_stockpile_targets(state.local_player_nation, com)) {
			text::add_line(state, contents, "trade_setting_filling");
		} else {

		}
	}
};

class commodity_price_trend : public image_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		auto current_price = state.world.commodity_get_price_record(com, (state.ui_date.value >> 4) % economy::price_history_length);
		auto previous_price = state.world.commodity_get_price_record(com, ((state.ui_date.value >> 4) + economy::price_history_length - 1) % economy::price_history_length);
		if(current_price > previous_price) {
			frame = 0;
		} else if(current_price < previous_price) {
			frame = 2;
		} else {
			frame = 1;
		}
	}
};

class trade_flow_data {
public:
	dcon::commodity_id trade_good;
	enum class type : uint8_t {
		factory,
		province,
		pop,
		military_army,
		military_navy,
	} type{};
	enum class value_type : uint8_t {
		used_by, produced_by, may_be_used_by
	} value_type{};
	union {
		dcon::factory_id factory_id;			 // factory
		dcon::province_id province_id;		 // province
		dcon::province_id pop_province_id; // pop
		dcon::army_id army_id;						 // army
		dcon::navy_id navy_id;						 // navy
	} data{};

	bool operator==(trade_flow_data const& o) const {
		if(value_type != o.value_type)
			return false;

		switch(type) {
		case type::factory:
			if(o.type != type::factory)
				return false;
			return data.factory_id == o.data.factory_id;
		case type::province:
			if(o.type != type::province)
				return false;
			return data.province_id == o.data.province_id;
		case type::pop:
			if(o.type != type::pop)
				return false;
			return data.pop_province_id == o.data.pop_province_id;
		case type::military_army:
			if(o.type != type::military_army)
				return false;
			return data.army_id == o.data.army_id;
		case type::military_navy:
			if(o.type != type::military_navy)
				return false;
			return data.navy_id == o.data.navy_id;
		default:
			return true;
		}
	}
	bool operator!=(trade_flow_data const& o) const {
		return !(*this == o);
	}
};
class trade_flow_entry : public listbox_row_element_base<trade_flow_data> {
	image_element_base* icon = nullptr;
	simple_text_element_base* title = nullptr;
	simple_text_element_base* value = nullptr;
	image_element_base* output_icon = nullptr;

public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "icon") {
			auto ptr = make_element_by_type<image_element_base>(state, id);
			icon = ptr.get();
			return ptr;
		} else if(name == "title") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			title = ptr.get();
			return ptr;
		} else if(name == "value") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			value = ptr.get();
			return ptr;
		} else if(name == "output_icon") {
			auto ptr = make_element_by_type<image_element_base>(state, id);
			output_icon = ptr.get();
			return ptr;
		} else {
			return nullptr;
		}
	}

	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);

		icon->frame = int32_t(content.type);
		if(content.type == trade_flow_data::type::military_navy)
			icon->frame = int32_t(trade_flow_data::type::military_army);

		output_icon->set_visible(state, content.value_type != trade_flow_data::value_type::produced_by);
		value->set_visible(state, content.value_type != trade_flow_data::value_type::may_be_used_by);
		float amount = 0.f;
		switch(content.type) {
		case trade_flow_data::type::factory:
		{
			auto fid = content.data.factory_id;
			auto ftid = state.world.factory_get_building_type(fid);
			switch(content.value_type) {
			case trade_flow_data::value_type::produced_by:
			{
				amount += state.world.factory_get_output(fid);
			} break;
			case trade_flow_data::value_type::used_by:
			{
				auto& inputs = state.world.factory_type_get_inputs(ftid);
				for(uint32_t i = 0; i < inputs.set_size; ++i)
					if(inputs.commodity_type[i] == commodity_id)
						amount += inputs.commodity_amounts[i];
				output_icon->frame = state.world.commodity_get_icon(state.world.factory_type_get_output(ftid));
			} break;
			case trade_flow_data::value_type::may_be_used_by:
				output_icon->frame = state.world.commodity_get_icon(state.world.factory_type_get_output(ftid));
				break;
			default:
				break;
			}
			auto name = state.world.factory_type_get_name(ftid);
			title->set_text(state, text::produce_simple_string(state, name));
		} break;
		case trade_flow_data::type::province:
		{
			auto pid = content.data.province_id;
			switch(content.value_type) {
			case trade_flow_data::value_type::produced_by:
			{
				amount += state.world.province_get_rgo_output(pid, content.trade_good);
			} break;
			case trade_flow_data::value_type::used_by:
			case trade_flow_data::value_type::may_be_used_by:
			default:
				break;
			}
			auto name = state.world.province_get_name(pid);
			title->set_text(state, text::produce_simple_string(state, name));
		} break;
		case trade_flow_data::type::pop:
			break;
		case trade_flow_data::type::military_army:
			break;
		case trade_flow_data::type::military_navy:
			break;
		default:
			break;
		}
		if(value->is_visible())
			value->set_text(state, text::format_float(amount, 2));
	}
};
class trade_flow_listbox_base : public listbox_element_base<trade_flow_entry, trade_flow_data> {
protected:
	std::string_view get_row_element_name() override {
		return "trade_flow_entry";
	}

	template<typename F>
	void populate_rows(sys::state& state, F&& factory_func, enum trade_flow_data::value_type vt) {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);
		for(auto const fat_stown_id : state.world.nation_get_state_ownership(state.local_player_nation)) {
			province::for_each_province_in_state_instance(state, fat_stown_id.get_state(), [&](dcon::province_id pid) {
				auto fat_id = dcon::fatten(state.world, pid);
				fat_id.for_each_factory_location_as_province([&](dcon::factory_location_id flid) {
					auto fid = state.world.factory_location_get_factory(flid);
					if(factory_func(fid)) {
						trade_flow_data td{};
						td.type = trade_flow_data::type::factory;
						td.value_type = vt;
						td.data.factory_id = fid;
						td.trade_good = commodity_id;
						row_contents.push_back(td);
					}
				});
				if(vt == trade_flow_data::value_type::produced_by)
					if(state.world.province_get_rgo_size(pid, commodity_id) > 0.f) {
						trade_flow_data td{};
						td.type = trade_flow_data::type::province;
						td.value_type = vt;
						td.data.province_id = pid;
						td.trade_good = commodity_id;
						row_contents.push_back(td);
					}
			});
		}
	}
};

class trade_flow_produced_by_listbox : public trade_flow_listbox_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);

		row_contents.clear();
		populate_rows(
				state,
				[&](dcon::factory_id fid) -> bool {
					auto ftid = state.world.factory_get_building_type(fid);
					return state.world.factory_type_get_output(ftid) == commodity_id;
				},
				trade_flow_data::value_type::produced_by);
		update(state);
	}
};
class trade_flow_used_by_listbox : public trade_flow_listbox_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);

		row_contents.clear();
		populate_rows(
				state,
				[&](dcon::factory_id fid) -> bool {
					auto ftid = state.world.factory_get_building_type(fid);
					auto& inputs = state.world.factory_type_get_inputs(ftid);
					for(uint32_t i = 0; i < inputs.set_size; ++i)
						if(inputs.commodity_type[i] == commodity_id)
							return inputs.commodity_amounts[i] > 0.f; // Some inputs taken
					return false;
				},
				trade_flow_data::value_type::used_by);
		update(state);
	}
};
class trade_flow_may_be_used_by_listbox : public trade_flow_listbox_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);

		row_contents.clear();
		populate_rows(
				state,
				[&](dcon::factory_id fid) -> bool {
					auto ftid = state.world.factory_get_building_type(fid);
					auto& inputs = state.world.factory_type_get_inputs(ftid);
					for(uint32_t i = 0; i < inputs.set_size; ++i)
						if(inputs.commodity_type[i] == commodity_id)
							return inputs.commodity_amounts[i] == 0.f; // No inputs intaken
					return false;
				},
				trade_flow_data::value_type::may_be_used_by);
		update(state);
	}
};

class trade_flow_producers_piechart : public piechart<dcon::nation_id> {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		distribution.clear();
		for(auto n : state.world.in_nation)
			if(n.get_owned_province_count() != 0)
				distribution.emplace_back(n.id, economy::supply(state, n, com));
		update_chart(state);
	}
};

class trade_flow_consumers_piechart : public piechart<dcon::nation_id> {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		distribution.clear();
		for(auto n : state.world.in_nation)
			if(n.get_owned_province_count() != 0)
				distribution.emplace_back(n.id, economy::demand(state, n, com));
		update_chart(state);
	}
};


class trade_flow_workers_piechart : public piechart<dcon::pop_type_id> {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		distribution.clear();
		float total = 0.f;
		{
			float amount = 0.f;
			for(const auto pc : state.world.nation_get_province_control(state.local_player_nation)) {
				for(const auto fl : pc.get_province().get_factory_location()) {
					if(fl.get_factory().get_building_type().get_output() == com)
						amount += fl.get_factory().get_output();
				}
			}
			total += amount;
			distribution.emplace_back(state.culture_definitions.primary_factory_worker, amount);
		}

		float imports = economy::import_volume(state, state.local_player_nation, com);
		distribution.emplace_back(state.culture_definitions.capitalists, imports);
		total += imports;

		{
			float amount = 0.f;
			for(const auto pc : state.world.nation_get_province_control(state.local_player_nation)) {
				amount += pc.get_province().get_rgo_output(com);
			}
			total += amount;
			distribution.emplace_back(state.culture_definitions.aristocrat, amount);
		}
		{
			auto amount = economy::artisan_output(state, com, state.local_player_nation);
			total += amount;
			distribution.emplace_back(state.culture_definitions.artisans, amount);
		}

		// remaining

		auto produced = economy::supply(state, state.local_player_nation, com);

		if(produced >= total) {
			distribution.emplace_back(state.culture_definitions.laborers, total - produced);
		}
		update_chart(state);
	}
};

class trade_flow_price_graph_window : public window_element_base {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "current_price_label") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			ptr->set_text(state, text::produce_simple_string(state, "alice_trade_flow_label"));
			ptr->base_data.size.x *= 2; // Nudge
			return ptr;
		} else if(name == "current_price_value"
			|| name == "price_linechart"
			|| name == "price_chart_low"
			|| name == "price_chart_time") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "price_chart_high") {
			auto ptr = make_element_by_type<invisible_element>(state, id);
			{
				auto ov_elm = make_element_by_type<image_element_base>(state, "generic_piechart_overlay");
				ov_elm->base_data.position.x = ptr->base_data.position.x;
				ov_elm->base_data.position.y = ptr->base_data.position.y;
				auto pc_elm = make_element_by_type<trade_flow_producers_piechart>(state, "generic_piechart");
				pc_elm->base_data.position.x += ov_elm->base_data.position.x;
				pc_elm->base_data.position.y += ov_elm->base_data.position.y;
				auto lg_elm = make_element_by_type<simple_text_element_base>(state, id);
				lg_elm->set_text(state, text::produce_simple_string(state, "alice_trade_flow_piechart_producers"));
				lg_elm->base_data.position.x = ptr->base_data.position.x;
				lg_elm->base_data.position.y = ptr->base_data.position.y - 8;
				add_child_to_front(std::move(lg_elm));
				add_child_to_front(std::move(pc_elm));
				add_child_to_front(std::move(ov_elm));
			}
			{
				auto ov_elm = make_element_by_type<image_element_base>(state, "generic_piechart_overlay");
				ov_elm->base_data.position.x = ptr->base_data.position.x + (ov_elm->base_data.size.x + 20) * 1;
				ov_elm->base_data.position.y = ptr->base_data.position.y;
				auto pc_elm = make_element_by_type<trade_flow_consumers_piechart>(state, "generic_piechart");
				pc_elm->base_data.position.x += ov_elm->base_data.position.x;
				pc_elm->base_data.position.y += ov_elm->base_data.position.y;
				auto lg_elm = make_element_by_type<simple_text_element_base>(state, id);
				lg_elm->set_text(state, text::produce_simple_string(state, "alice_trade_flow_piechart_consumers"));
				lg_elm->base_data.position.x = ptr->base_data.position.x + (ov_elm->base_data.size.x + 20) * 1;
				lg_elm->base_data.position.y = ptr->base_data.position.y - 8;
				add_child_to_front(std::move(lg_elm));
				add_child_to_front(std::move(pc_elm));
				add_child_to_front(std::move(ov_elm));
			}
			{
				auto ov_elm = make_element_by_type<image_element_base>(state, "generic_piechart_overlay");
				ov_elm->base_data.position.x = ptr->base_data.position.x + (ov_elm->base_data.size.x + 20) * 2;
				ov_elm->base_data.position.y = ptr->base_data.position.y;
				auto pc_elm = make_element_by_type<trade_flow_workers_piechart>(state, "generic_piechart");
				pc_elm->base_data.position.x += ov_elm->base_data.position.x;
				pc_elm->base_data.position.y += ov_elm->base_data.position.y;
				auto lg_elm = make_element_by_type<simple_text_element_base>(state, id);
				lg_elm->set_text(state, text::produce_simple_string(state, "alice_trade_flow_piechart_workforce"));
				lg_elm->base_data.position.x = ptr->base_data.position.x + (ov_elm->base_data.size.x + 20) * 2;
				lg_elm->base_data.position.y = ptr->base_data.position.y - 8;
				add_child_to_front(std::move(lg_elm));
				add_child_to_front(std::move(pc_elm));
				add_child_to_front(std::move(ov_elm));
			}
			return ptr;
		} else {
			return nullptr;
		}
	}
};

class trade_flow_total_produced_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);

		auto amount = 0.f;
		for(auto const fat_stown_id : state.world.nation_get_state_ownership(state.local_player_nation)) {
			province::for_each_province_in_state_instance(state, fat_stown_id.get_state(), [&](dcon::province_id pid) {
				auto fat_id = dcon::fatten(state.world, pid);
				fat_id.for_each_factory_location_as_province([&](dcon::factory_location_id flid) {
					auto fid = state.world.factory_location_get_factory(flid);
					auto ftid = state.world.factory_get_building_type(fid);
					if(state.world.factory_type_get_output(ftid) == commodity_id)
						amount += state.world.factory_get_output(fid);
				});
				if(state.world.province_get_rgo(pid) == commodity_id)
					amount += state.world.province_get_rgo_output(pid, commodity_id);
			});
		}

		set_text(state, text::format_float(amount, 2));
	}
};
class trade_flow_total_used_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);
		set_text(state, text::format_float(economy::estimate_factory_consumption(state, commodity_id, state.local_player_nation), 2));
	}
};

class trade_flow_window : public window_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		window_element_base::on_create(state);
		set_visible(state, false);
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "close_button") {
			return make_element_by_type<generic_close_button>(state, id);
		} else if(name == "trade_flow_bg") {
			return make_element_by_type<draggable_target>(state, id);
		} else if(name == "material_name") {
			return make_element_by_type<generic_name_text<dcon::commodity_id>>(state, id);
		} else if(name == "material_icon_big") {
			return make_element_by_type<commodity_image>(state, id);
		} else if(name == "header_produced_by") {
			auto ptr = make_element_by_type<single_multiline_text_element_base>(state, id);
			ptr->text_id = text::find_or_add_key(state, "alice_trade_flow_produced", true);
			return ptr;
		} else if(name == "header_used_by") {
			auto ptr = make_element_by_type<single_multiline_text_element_base>(state, id);
			ptr->text_id = text::find_or_add_key(state, "alice_trade_flow_consumed", true);
			return ptr;
		} else if(name == "header_may_be_used_by") {
			auto ptr = make_element_by_type<single_multiline_text_element_base>(state, id);
			ptr->text_id = text::find_or_add_key(state, "trade_flow_may_be_used", true);
			return ptr;
		} else if(name == "total_produced_text") {
			auto ptr = make_element_by_type<single_multiline_text_element_base>(state, id);
			ptr->text_id = text::find_or_add_key(state, "trade_flow_total_produced", true);
			ptr->base_data.position.x += 48; // Nudge
			return ptr;
		} else if(name == "total_used_text") {
			auto ptr = make_element_by_type<single_multiline_text_element_base>(state, id);
			ptr->text_id = text::find_or_add_key(state, "trade_flow_total_used", true);
			ptr->base_data.position.x += 48; // Nudge
			return ptr;
		} else if(name == "total_produced_value") {
			return make_element_by_type<trade_flow_total_produced_text>(state, id);
		} else if(name == "total_used_value") {
			return make_element_by_type<trade_flow_total_used_text>(state, id);
		} else if(name == "price_graph") {
			return make_element_by_type<trade_flow_price_graph_window>(state, id);
		} else if(name == "produced_by_listbox") {
			return make_element_by_type<trade_flow_produced_by_listbox>(state, id);
		} else if(name == "used_by_listbox") {
			return make_element_by_type<trade_flow_used_by_listbox>(state, id);
		} else if(name == "may_be_used_by_listbox") {
			return make_element_by_type<trade_flow_may_be_used_by_listbox>(state, id);
		} else {
			return nullptr;
		}
	}
};


std::string name_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	std::string padding = item.index() < 10 ? "0" : "";
	std::string description = "@$" + padding + std::to_string(item.index());

	return description + text::get_name_as_string(
		state,
		dcon::fatten(state.world, item)
	);
};

bool compare_price(sys::state& state, element_base* container, const dcon::commodity_id a, const  dcon::commodity_id b) {
	auto av = state.world.commodity_get_median_price(a);
	auto bv = state.world.commodity_get_median_price(b);
	if(av != bv)
		return av > bv;
	else
		return a.index() < b.index();
}

std::string price_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	return text::format_money(state.world.commodity_get_median_price(item));
};
std::string supply_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	return text::format_float(economy::supply(state, item));
};
std::string demand_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	return text::format_float(economy::demand(state, item));
};
std::string balance_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	auto supply = economy::supply(state, item);
	auto demand = economy::demand(state, item);
	auto balance = (supply + 0.0001f) / (demand + 0.0001f);
	return text::format_float(balance);
};
std::string stockpile_market_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	return text::format_float(economy::market_pool(state, item));
};
std::string stockpile_player_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	return text::format_float(state.world.nation_get_total_stockpiles(state.local_player_nation, item));
};
std::string stockpile_target_player_view_commodity_id(sys::state& state, element_base* container, dcon::commodity_id item) {
	return text::format_float(state.world.nation_get_stockpile_targets(state.local_player_nation, item));
};

bool compare_name(sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
	auto value_a = text::get_name_as_string(
		state,
		dcon::fatten(state.world, a)
	);
	auto value_b = text::get_name_as_string(
		state,
		dcon::fatten(state.world, b)
	);

	if(value_a != value_b)
		return value_a > value_b;
	else
		return a.index() < b.index();
}
bool compare_supply(sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
	auto value_a = economy::supply(state, a);
	auto value_b = economy::supply(state, b);
	if(value_a != value_b)
		return value_a > value_b;
	else
		return a.index() < b.index();
}
bool compare_demand(sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
	auto value_a = economy::demand(state, a);
	auto value_b = economy::demand(state, b);
	if(value_a != value_b)
		return value_a > value_b;
	else
		return a.index() < b.index();
}
bool compare_balance(sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
	auto supply_a = economy::supply(state, a);
	auto demand_a = economy::demand(state, a);
	auto balance_a = (supply_a + 0.0001f) / (demand_a + 0.0001f);;

	auto supply_b = economy::supply(state, b);
	auto demand_b = economy::demand(state, b);
	auto balance_b = (supply_b + 0.0001f) / (demand_b + 0.0001f);;

	if(balance_a != balance_b)
		return balance_a > balance_b;
	else
		return a.index() < b.index();
}
bool compare_stockpile_market(sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
	auto value_a = economy::market_pool(state, a);
	auto value_b = economy::market_pool(state, b);
	if(value_a != value_b)
		return value_a > value_b;
	else
		return a.index() < b.index();
}
bool compare_stockpile_player(sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
	auto value_a = state.world.nation_get_total_stockpiles(state.local_player_nation, a);
	auto value_b = state.world.nation_get_total_stockpiles(state.local_player_nation, b);
	if(value_a != value_b)
		return value_a > value_b;
	else
		return a.index() < b.index();
}

static table::column<dcon::commodity_id> trade_good_name_column = {
	.sortable = true,
	.header = "trade_good_name_header",
	.compare = compare_name,
	.view = name_view_commodity_id,
	.cell_definition_string = "thin_cell_name",
	.header_definition_string = "thin_cell_name"
};
static table::column<dcon::commodity_id> trade_good_price_column = {
	.sortable = true,
	.header = "price",
	.compare = compare_price,
	.view = price_view_commodity_id,
	.cell_definition_string = "thin_cell_number"
};

static table::column<dcon::commodity_id> trade_good_supply_column = {
	.sortable = true,
	.header = "supply",
	.compare = compare_supply,
	.view = supply_view_commodity_id,
	.cell_definition_string = "thin_cell_number"
};
static table::column<dcon::commodity_id> trade_good_demand_column = {
	.sortable = true,
	.header = "demand",
	.compare = compare_demand,
	.view = demand_view_commodity_id,
	.cell_definition_string = "thin_cell_number"
};
static table::column<dcon::commodity_id> trade_good_balance_column = {
	.sortable = true,
	.header = "balance",
	.compare = compare_balance,
	.view = balance_view_commodity_id,
	.cell_definition_string = "thin_cell_number"
};
static table::column<dcon::commodity_id> trade_good_market_stockpile_column = {
	.sortable = true,
	.header = "market_stockpiles",
	.compare = compare_stockpile_market,
	.view = stockpile_market_view_commodity_id,
	.cell_definition_string = "thin_cell_number"
};
static table::column<dcon::commodity_id> trade_good_player_stockpile_column = {
	.sortable = true,
	.header = "national_stockpile",
	.compare = compare_stockpile_player,
	.view = stockpile_player_view_commodity_id,
	.cell_definition_string = "thin_cell_number"
};


static table::column<dcon::commodity_id> trade_good_player_gov_needs = {
	.sortable = true,
	.header = "government_need",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::government_consumption(state, state.local_player_nation, a);
		auto bv = economy::government_consumption(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::government_consumption(state, state.local_player_nation, id);
		return text::format_float(value);
	}
};

static table::column<dcon::commodity_id> trade_good_player_price = {
	.sortable = true,
	.header = "price_nation",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::price_slow(state, state.local_player_nation, a);
		auto bv = economy::price_slow(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::price_slow(state, state.local_player_nation, id);
		return text::format_money(value);
	}
};

static table::column<dcon::commodity_id> trade_good_player_factory_needs = {
	.sortable = true,
	.header = "factory_need",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::estimate_factory_consumption(state, a, state.local_player_nation);
		auto bv = economy::estimate_factory_consumption(state, b, state.local_player_nation);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::estimate_factory_consumption(state, id, state.local_player_nation);
		return text::format_float(value);
	}
};


static table::column<dcon::commodity_id> trade_good_player_production_artisan = {
	.sortable = true,
	.header = "artisan_production",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::artisan_output(state, a, state.local_player_nation);
		auto bv = economy::artisan_output(state, b, state.local_player_nation);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::artisan_output(state, id, state.local_player_nation);
		return text::format_float(value);
	}
};

static table::column<dcon::commodity_id> trade_good_player_pop_needs = {
	.sortable = true,
	.header = "pop_need",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::nation_pop_consumption(state, state.local_player_nation, a);
		auto bv = economy::nation_pop_consumption(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::nation_pop_consumption(state, state.local_player_nation, id);
		return text::format_float(value);
	}
};

static table::column<dcon::commodity_id> trade_good_production_rgo = {
	.sortable = true,
	.header = "rgo_production",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = 0.f;
		auto bv = 0.f;
		for(auto p : state.world.in_province) {
			if(p.get_nation_from_province_ownership()) {
				av += p.get_rgo_output(a);
			}
		}
		for(auto p : state.world.in_province) {
			if(p.get_nation_from_province_ownership()) {
				bv += p.get_rgo_output(b);
			}
		}
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = 0.f;
		for(auto p : state.world.in_province) {
			if(p.get_nation_from_province_ownership()) {
				value += p.get_rgo_output(id);
			}
		}
		return text::format_float(value);
	}
};

static table::column<dcon::commodity_id> trade_good_production_artisan = {
	.sortable = true,
	.header = "artisan_production",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = 0.f;
		auto bv = 0.f;
		for(auto n : state.world.in_province) {
			av += n.get_artisan_actual_production(a);
		}
		for(auto n : state.world.in_province) {
			bv += n.get_artisan_actual_production(b);
		}
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = 0.f;
		for(auto n : state.world.in_province) {
			value += n.get_artisan_actual_production(id);
		}
		return text::format_float(value);
	}
};

static table::column<dcon::commodity_id> trade_good_production_factory = {
	.sortable = true,
	.header = "factory_production",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = 0.f;
		auto bv = 0.f;
		for(auto f : state.world.in_factory) {
			if(f.get_building_type().get_output() == a)
				av += f.get_output();
		}
		for(auto f : state.world.in_factory) {
			if(f.get_building_type().get_output() == b)
				bv += f.get_output();
		}
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = 0.f;
		for(auto f : state.world.in_factory) {
			if(f.get_building_type().get_output() == id)
				value += f.get_output();
		}
		return text::format_float(value);
	}
};

/*
table::column<dcon::commodity_id> trade_good_artisan_distribution = {
table::column<dcon::commodity_id> trade_good_artisan_distribution = {
	.sortable = true,
	.header = "artisan_distribution",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::get_artisan_distribution_slow(state, state.local_player_nation, a);
		auto bv = economy::get_artisan_distribution_slow(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::get_artisan_distribution_slow(state, state.local_player_nation, id) * 1000.f;
		return text::format_float(value, 4);
	}
};
*/

static table::column<dcon::commodity_id> trade_good_satisfaction = {
	.sortable = true,
	.header = "artisan_distribution",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::demand_satisfaction(state, state.local_player_nation, a);
		auto bv = economy::demand_satisfaction(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::demand_satisfaction(state, state.local_player_nation, id);
		return text::format_percentage(value, 1);
	}
};

static table::column<dcon::commodity_id> trade_good_produced_nation = {
	.sortable = true,
	.header = "produced_nation",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::supply(state, state.local_player_nation, a);
		auto bv = economy::supply(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::supply(state, state.local_player_nation, id);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::commodity_id> trade_good_consumed_nation = {
	.sortable = true,
	.header = "consumed_nation",
	.compare = [](sys::state& state, element_base* container, dcon::commodity_id a, dcon::commodity_id b) {
		auto av = economy::consumption(state, state.local_player_nation, a);
		auto bv = economy::consumption(state, state.local_player_nation, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::commodity_id id) {
		auto value = economy::consumption(state, state.local_player_nation, id);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::nation_id> nation_price = {
	.sortable = true,
	.header = "price_nation",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::price_slow(state, a, good);
		auto bv = economy::price_slow(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::price_slow(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::nation_id> trade_table_nation_name = {
	.sortable = true,
	.header = "nation_name",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto av = text::produce_simple_string(state, text::get_name(state, a));
		auto bv = text::produce_simple_string(state, text::get_name(state, b));
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto niid = state.world.nation_get_identity_from_identity_holder(id);
		auto ii = state.world.national_identity_get_identifying_int(niid);
		auto tag = nations::int_to_tag(ii);
		auto prefix = "@" + tag;

		auto value = prefix + text::produce_simple_string(state, text::get_name(state, id));
		return value;
	},
	.cell_definition_string = "thin_cell_name",
	.header_definition_string = "thin_cell_name"
};

static table::column<dcon::nation_id> nation_production = {
	.sortable = true,
	.header = "produced_nation",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::supply(state, a, good);
		auto bv = economy::supply(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::supply(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::nation_id> nation_demand = {
	.sortable = true,
	.header = "demanded_nation",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::demand(state, a, good);
		auto bv = economy::demand(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::demand(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::nation_id> nation_consumption = {
	.sortable = true,
	.header = "consumed_nation",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::consumption(state, a, good);
		auto bv = economy::consumption(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::consumption(state, id, good);
		return text::format_float(value, 1);
	}
};


static table::column<dcon::market_id> market_name = {
	.sortable = true,
	.header = "market_name",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		auto sa = state.world.market_get_zone_from_local_market(a);
		auto sb = state.world.market_get_zone_from_local_market(b);

		auto pa = state.world.state_instance_get_capital(sa);
		auto pb = state.world.state_instance_get_capital(sb);

		auto av = text::produce_simple_string(state, pa.get_name());
		auto bv = text::produce_simple_string(state, pb.get_name());
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		auto s = state.world.market_get_zone_from_local_market(id);
		auto p = state.world.state_instance_get_capital(s);
		auto value = text::produce_simple_string(state, p.get_name());
		return value;
	},
	.cell_definition_string = "thin_cell_name",
	.header_definition_string = "thin_cell_name"
};

static table::column<dcon::market_id> market_production = {
	.sortable = true,
	.header = "produced_nation",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::supply(state, a, good);
		auto bv = economy::supply(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::supply(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::market_id> market_demand = {
	.sortable = true,
	.header = "demanded_nation",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::demand(state, a, good);
		auto bv = economy::demand(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::demand(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::market_id> market_consumption = {
	.sortable = true,
	.header = "consumed_nation",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::consumption(state, a, good);
		auto bv = economy::consumption(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::consumption(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::market_id> market_stockpile = {
	.sortable = true,
	.header = "stockpile_market",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = state.world.market_get_stockpile(a, good);
		auto bv = state.world.market_get_stockpile(b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = state.world.market_get_stockpile(id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::market_id> market_price = {
	.sortable = true,
	.header = "price_market",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::price_slow(state, a, good);
		auto bv = economy::price_slow(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::price_slow(state, id, good);
		return text::format_float(value, 1);
	}
};

static table::column<dcon::market_id> market_artisan_profit = {
	.sortable = true,
	.header = "w_artisan_profit",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::base_artisan_output_cost(state, a, good) - economy::base_artisan_input_cost(state, a, good);
		auto bv = economy::base_artisan_output_cost(state, b, good) - economy::base_artisan_input_cost(state, b, good);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::base_artisan_output_cost(state, id, good) - economy::base_artisan_input_cost(state, id, good);
		return text::format_float(value, 3);
	}
};

static table::column<dcon::market_id> market_artisan_score = {
	.sortable = true,
	.header = "w_artisan_distribution",
	.compare = [](sys::state& state, element_base* container, dcon::market_id a, dcon::market_id b) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto av = economy::artisan_employment_target(state, good, a);
		auto bv = economy::artisan_employment_target(state, good, b);
		if(av != bv)
			return av > bv;
		else
			return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::market_id id) {
		dcon::commodity_id good = retrieve<dcon::commodity_id>(state, container);
		auto value = economy::artisan_employment_target(state, good, id);
		return text::format_float(value, 3);
	}
};

class trade_details_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);
		Cyto::Any dt_payload = trade_details_open_window{ commodity_id };
		state.ui_state.trade_subwindow->impl_get(state, dt_payload);
	}
};

class trade_confirm_trade_button : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		// TODO: change stockpile settings option?
		//float famount = retrieve<float>(state, parent);
		//auto cid = retrieve<dcon::commodity_id>(state, parent);
		//command::change_stockpile_settings(state, state.local_player_nation, cid, famount, false);
	}
};

class prices_line_graph : public line_graph {
public:
	prices_line_graph()
		: line_graph(32) {
	}

	void on_create(sys::state& state) noexcept override {
		line_graph::on_create(state);
	}

	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);

		assert(economy::price_history_length >= 32);

		std::vector<float> datapoints(32);
		auto newest_index = economy::most_recent_price_record_index(state, 0);
		for(uint32_t i = 0; i < 32; ++i) {
			datapoints[i] = state.world.commodity_get_price_record(com, (newest_index + i + economy::price_history_length - 32) % economy::price_history_length);
		}
		set_data_points(state, datapoints);
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		line_graph::render(state, x, y);
	}
};

class price_chart_high : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);

		auto newest_index = economy::most_recent_price_record_index(state, 0);
		float max_price = state.world.commodity_get_price_record(com, newest_index);

		for(int32_t i = 1; i < 32; ++i) {
			max_price = std::max(state.world.commodity_get_price_record(com, (newest_index + i + economy::price_history_length - 32) % economy::price_history_length), max_price);
		}
		set_text(state, text::format_money(max_price));
	}
};

class price_chart_low : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);

		auto newest_index = economy::most_recent_price_record_index(state, 0);
		float min_price = state.world.commodity_get_price_record(com, newest_index);

		for(int32_t i = 1; i < 32; ++i) {
			min_price = std::min(state.world.commodity_get_price_record(com, (newest_index + i + economy::price_history_length - 32) % economy::price_history_length), min_price);
		}
		set_text(state, text::format_money(min_price));
	}
};

class stockpile_sell_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		if(state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com)) {
			frame = 1;
		} else {
			frame = 0;
		}
	}

	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		button_element_base::render(state, x, y);
	}

	void button_action(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		command::change_stockpile_settings(state, state.local_player_nation, com, state.world.nation_get_stockpile_targets(state.local_player_nation, com), !state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com));
	}

	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}

	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		bool releasing = com && state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com);
		add_raw_tooltip_line(state, contents,
			releasing ? "Modo actual: MERCADO (abasteciendo mercado interno)" : "Modo actual: GUARDAR (uso estatal)",
			text::text_color::gold);
		add_raw_tooltip_line(state, contents, "Guardar: llena el stockpile para ejercito, armada y construcciones estatales.");
		add_raw_tooltip_line(state, contents, "Mercado: inyecta diariamente stockpile al deficit de tus fabricas y POPs cobrando el precio local.", text::text_color::green);
	}
};

class stockpile_sell_label : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		set_text(state, state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com) ? "Mercado" : "Guardar");
	}
};

class stockpile_slider_label : public simple_text_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		set_text(state, text::produce_simple_string(state, "trade_stockpile_target"));
	}
	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		simple_text_element_base::render(state, x, y);
	}
};

class stockpile_amount_label : public simple_text_element_base {
public:
	void on_create(sys::state& state) noexcept override {

	}
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		set_text(state, text::produce_simple_string(state, "trade_stockpile_current") +text::prettify(  int64_t(state.world.nation_get_total_stockpiles(state.local_player_nation, com)) ));
	}
};

class detail_domestic_production : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		text::substitution_map m;
		text::add_to_substitution_map(m, text::variable_type::val, text::pretty_integer{ int64_t(economy::production(state, state.local_player_nation, com)) });
		set_text(state, text::resolve_string_substitution(state, "produced_detail_remove", m));
	}
};

struct stockpile_target_change {
	float value;
};
struct get_stockpile_target {
	float value;
};

class trade_slider : public scrollbar {
public:
	void on_value_change(sys::state& state, int32_t v) noexcept final {
		float a = std::pow(10.0f, float(v) * (6.0f / 2000.0f)) - 1.0f;
		send(state, parent, stockpile_target_change{ a });
		if(state.ui_state.drag_target != slider)
			commit_changes(state);
	}

	void on_update(sys::state& state) noexcept final {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		if(!com)
			return;

		if(state.ui_state.drag_target == slider) {

		} else {
			auto value = state.world.nation_get_stockpile_targets(state.local_player_nation, com);
			auto a = std::log10(value + 1.0f);
			auto b = a * (2000.0f / 6.0f);
			update_raw_value(state, int32_t(b));

			send(state, parent, stockpile_target_change{ value });
		}
	}
	void impl_render(sys::state& state, int32_t x, int32_t y) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		scrollbar::impl_render(state, x, y);
	}
	void on_drag_finish(sys::state& state) noexcept override {
		commit_changes(state);
	}
	void commit_changes(sys::state& state) noexcept {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		float v = std::pow(10.0f, float(raw_value()) * (6.0f / 2000.0f)) - 1.0f;
		command::change_stockpile_settings(state, state.local_player_nation, com, v, state.world.nation_get_drawing_on_stockpiles(state.local_player_nation, com));
	}
};

class trade_slider_amount : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto val = retrieve<get_stockpile_target>(state, parent);
		text::substitution_map m;
		text::add_to_substitution_map(m, text::variable_type::val, text::pretty_integer{ int64_t(val.value) });
		set_text(state, text::resolve_string_substitution(state, "government_stockpiles_target", m));
	}
};

class commodity_price_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto commodity_id = retrieve<dcon::commodity_id>(state, parent);
		set_text(state, text::format_money(state.world.commodity_get_median_price(commodity_id)));
	}
};

class detail_contract_status_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		auto player = state.local_player_nation;
		if(!com || !player) {
			set_text(state, "");
			return;
		}
		int32_t active_cnt = 0;
		state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
			if(!state.world.trade_contract_get_is_pending(id)
			&& state.world.trade_contract_get_commodity(id) == com
			&& (state.world.trade_contract_get_buyer(id) == player || state.world.trade_contract_get_seller(id) == player)) {
				++active_cnt;
			}
		});
		std::string msg = "Contratos activos: " + std::to_string(active_cnt) + "\n";
		if(economy::is_strategic_military_commodity(state, com)) {
			auto supplier = economy::find_accessible_military_supplier(state, player, com, 1.0f);
			if(supplier) {
				msg += "Suministro militar: OK (" + get_nation_display_name(state, supplier) + ")";
			} else {
				msg += "ALERTA: Sin proveedor militar!";
			}
		} else {
			msg += "Acuerdos bilaterales disponibles";
		}
		set_text(state, msg);
	}
};

class detail_world_market_info_text : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		auto player = state.local_player_nation;
		if(!com || !player) {
			set_text(state, "");
			return;
		}
		auto bal = economy::get_nation_commodity_balance(state, player, com);
		float price = state.world.commodity_get_median_price(com);
		if(price <= 0.0f) price = bal.avg_price;
		std::string sign = bal.surplus >= 0.0f ? "+" : "";
		std::string msg = "Prod: " + fmt_num1(bal.production) + " | Dem: " + fmt_num1(bal.demand) + "\n";
		msg += "Balance: " + sign + fmt_num1(bal.surplus) + " | Precio: " + text::format_money(price);
		set_text(state, msg);
	}
};

template<bool IsBuy>
class negotiate_deal_button : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, IsBuy ? "Comprar / Pedir" : "Vender / Ofrecer");
	}
	void button_action(sys::state& state) noexcept override {
		auto com = retrieve<dcon::commodity_id>(state, parent);
		if(com) {
			send(state, parent, signal_open_deal_popup{ com, IsBuy });
		}
	}
};

class view_producers_button : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Ver Productores");
	}
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_trade_good_table{});
	}
};

class open_dashboard_button : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Panel Avanzado");
	}
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_open_dashboard{});
	}
};

class trade_details_window : public window_element_base {
	simple_text_element_base* slider_value_display = nullptr;

public:
	float trade_amount = 0.0f;

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "trade_flow_bg") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "goods_icon") {
			return make_element_by_type<commodity_image>(state, id);
		} else if(name == "goods_title") {
			return make_element_by_type<generic_name_text<dcon::commodity_id>>(state, id);
		} else if(name == "goods_price") {
			return make_element_by_type<commodity_price_text>(state, id);
		} else if(name == "automate_label") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "automate") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "price_linechart") {
			return make_element_by_type<prices_line_graph>(state, id);
		} else if(name == "price_chart_low") {
			return make_element_by_type<price_chart_low>(state, id);
		} else if(name == "price_chart_high") {
			return make_element_by_type<price_chart_high>(state, id);
		} else if(name == "price_chart_time") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "sell_stockpile") {
			return make_element_by_type<stockpile_sell_button>(state, id);
		} else if(name == "sell_stockpile_label") {
			return make_element_by_type<stockpile_sell_label>(state, id);
		} else if(name == "sell_slidier_desc") {
			return make_element_by_type<stockpile_slider_label>(state, id);
		} else if(name == "sell_slider") {
			return make_element_by_type<trade_slider>(state, id);
		} else if(name == "slider_value") {
			auto ptr = make_element_by_type<trade_slider_amount>(state, id);
			slider_value_display = ptr.get();
			return ptr;
		} else if(name == "confirm_trade") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "goods_stockpile_amount") {
			return make_element_by_type<stockpile_amount_label>(state, id);
		} else if(name == "goods_details") {
			return make_element_by_type<trade_details_button>(state, id);
		} else if(name == "goods_need_gov_desc") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "goods_need_factory_desc") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "produced_detail_desc") {
			return make_element_by_type<detail_domestic_production>(state, id);
		} else if(name == "goods_need_pop_desc") {
			return make_element_by_type<invisible_element>(state, id);
		} else if(name == "contract_status_text") {
			return make_element_by_type<detail_contract_status_text>(state, id);
		} else if(name == "negotiate_buy_btn") {
			return make_element_by_type<negotiate_deal_button<true>>(state, id);
		} else if(name == "negotiate_sell_btn") {
			return make_element_by_type<negotiate_deal_button<false>>(state, id);
		} else if(name == "world_market_info_text") {
			return make_element_by_type<detail_world_market_info_text>(state, id);
		} else if(name == "view_producers_btn") {
			return make_element_by_type<view_producers_button>(state, id);
		} else if(name == "open_dashboard_btn") {
			return make_element_by_type<open_dashboard_button>(state, id);
		} else {
			return nullptr;
		}
	}

	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<get_stockpile_target>()) {
			payload = get_stockpile_target{ trade_amount };
			return message_result::consumed;
		} else if(payload.holds_type<stockpile_target_change>()) {
			trade_amount = any_cast<stockpile_target_change>(payload).value;
			slider_value_display->impl_on_update(state);
			return message_result::consumed;
		}

		return message_result::unseen;
	}
};

class stockpile_buy_from_stockpile_hint : public button_element_base {
	uint8_t index = 0;
	uint8_t subindex = 0;
	uint8_t click_amount = 0;
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		subindex = 0;
		if(state.network_mode != sys::network_mode_type::single_player) {
			index = 3;
		} else {
			index = uint8_t(state.game_seed % 3);
		}
	}

	void on_update(sys::state& state) noexcept override {

	}

	void render(sys::state& state, int32_t x, int32_t y) noexcept override {
		if(index == 1 && subindex == 2) {
			return; //no render
		}
		button_element_base::render(state, x, y);
	}

	void button_action(sys::state& state) noexcept override {
		if(index == 1) {
			click_amount++;
			if(click_amount >= 10)
				subindex = 1;
			if(click_amount >= 15)
				subindex = 2;
		}
	}

	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}

	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		std::string key = "alice_stockpile_button_" + std::to_string(index) + "_" + std::to_string(subindex);
		text::add_line(state, contents, key);
	}
};

class trade_contract_row_info : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		auto player = state.local_player_nation;
		if(!tc || !player) {
			set_text(state, "");
			return;
		}
		auto buyer = state.world.trade_contract_get_buyer(tc);
		auto seller = state.world.trade_contract_get_seller(tc);
		auto cid = state.world.trade_contract_get_commodity(tc);
		bool is_buying = (buyer == player);
		bool is_rep = state.world.trade_contract_get_is_reparation(tc);
		auto other = is_buying ? seller : buyer;
		std::string good_name = text::produce_simple_string(state, state.world.commodity_get_name(cid));
		float req_amt = state.world.trade_contract_get_amount(tc);
		float tot_del = state.world.trade_contract_get_total_delivered(tc);
		if(is_rep) {
			std::string dir = is_buying ? "[TRIBUTO +] " : "[TRIBUTO -] ";
			std::string msg = dir + good_name + (is_buying ? " <- " : " -> ") + get_nation_display_name(state, other) + "\n";
			auto exp = state.world.trade_contract_get_expires_date(tc);
			uint32_t days_left = (exp && exp.value > state.current_date.value) ? (exp.value - state.current_date.value) : 0u;
			uint32_t months_left = (days_left + 29u) / 30u;
			msg += fmt_num1(req_amt) + "/d GRATIS | Total: " + fmt_num1(tot_del) + " | Restan: " + std::to_string(months_left) + "m";
			set_text(state, msg);
			return;
		}
		std::string dir = is_buying ? "[COMPRA] " : "[VENTA] ";
		std::string msg = dir + good_name + (is_buying ? " <- " : " -> ") + get_nation_display_name(state, other) + "\n";
		float mult = state.world.trade_contract_get_price_multiplier(tc);
		float last_del = state.world.trade_contract_get_last_delivered(tc);
		uint32_t created = state.world.trade_contract_get_created_date(tc).value;
		uint32_t days_active = (state.current_date.value > created) ? (state.current_date.value - created) : 0u;
		uint32_t months_active = days_active / 30u;
		auto s_bal = economy::get_nation_commodity_balance(state, seller, cid);
		float unit_p = std::max(1.0f, s_bal.avg_price * mult);
		bool proposer_is_buyer = (state.world.trade_contract_get_proposer(tc) == buyer);
		float rel_est = economy::compute_trade_relation_gain(
			state, cid, (last_del > 0.01f ? last_del : req_amt), unit_p, mult, proposer_is_buyer, days_active, false);
		msg += fmt_num1(req_amt) + "/d @ "
			+ fmt_mult(mult)
			+ " | Total: " + fmt_num1(tot_del)
			+ " | +" + fmt_num1(rel_est) + " rel/m (" + std::to_string(months_active) + "m)";
		set_text(state, msg);
	}
};

class trade_contract_cancel_btn : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Cancelar");
	}
	void on_update(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		auto player = state.local_player_nation;
		if(!tc || !player) {
			disabled = true;
			return;
		}
		bool is_rep = state.world.trade_contract_get_is_reparation(tc);
		if(is_rep) {
			auto seller = state.world.trade_contract_get_seller(tc);
			auto exp = state.world.trade_contract_get_expires_date(tc);
			if(player == seller && exp && state.current_date < exp) {
				disabled = true;
				set_button_text(state, "Bloqueado");
			} else {
				disabled = false;
				set_button_text(state, "Perdonar");
			}
		} else {
			disabled = false;
			set_button_text(state, "Cancelar");
		}
	}
	void button_action(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		if(tc && state.local_player_nation) {
			command::cancel_trade_contract(state, state.local_player_nation, tc);
		}
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		auto player = state.local_player_nation;
		if(!tc || !player) {
			return;
		}
		if(state.world.trade_contract_get_is_reparation(tc)) {
			auto seller = state.world.trade_contract_get_seller(tc);
			auto box = text::open_layout_box(contents);
			if(player == seller) {
				text::add_to_layout_box(state, contents, box, std::string_view("Tributo de guerra: no se puede cancelar hasta que expire."));
			} else {
				text::add_to_layout_box(state, contents, box, std::string_view("Perdonar anticipadamente este tributo de guerra (sin penalizacion)."));
			}
			text::close_layout_box(contents, box);
		}
	}
};

class trade_contract_row : public listbox_row_element_base<dcon::trade_contract_id> {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "row_good_icon") {
			return make_element_by_type<commodity_image>(state, id);
		} else if(name == "row_info") {
			return make_element_by_type<trade_contract_row_info>(state, id);
		} else if(name == "row_cancel_btn") {
			return make_element_by_type<trade_contract_cancel_btn>(state, id);
		}
		return nullptr;
	}
	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<dcon::commodity_id>()) {
			payload.emplace<dcon::commodity_id>(content ? state.world.trade_contract_get_commodity(content) : dcon::commodity_id{});
			return message_result::consumed;
		}
		return listbox_row_element_base<dcon::trade_contract_id>::get(state, payload);
	}
};

class contracts_active_listbox : public listbox_element_base<trade_contract_row, dcon::trade_contract_id> {
protected:
	std::string_view get_row_element_name() override {
		return "alice_trade_contract_row";
	}
public:
	void on_update(sys::state& state) noexcept override {
		row_contents.clear();
		auto player = state.local_player_nation;
		if(player) {
			state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
				if(!state.world.trade_contract_get_is_pending(id)
				&& (state.world.trade_contract_get_buyer(id) == player || state.world.trade_contract_get_seller(id) == player)) {
					row_contents.push_back(id);
				}
			});
		}
		update(state);
	}
};

class contracts_active_window_t : public window_element_base {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "contracts_header") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			ptr->set_text(state, "Contratos Comerciales Activos");
			return ptr;
		} else if(name == "contracts_col_labels") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			ptr->set_text(state, "Tipo / Bien / Socio / Cantidad / Precio / Entregado");
			return ptr;
		} else if(name == "contracts_listbox") {
			return make_element_by_type<contracts_active_listbox>(state, id);
		}
		return nullptr;
	}
};

class trade_offer_row_info : public simple_text_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		auto player = state.local_player_nation;
		if(!tc || !player) {
			set_text(state, "");
			return;
		}
		auto buyer = state.world.trade_contract_get_buyer(tc);
		auto seller = state.world.trade_contract_get_seller(tc);
		auto proposer = state.world.trade_contract_get_proposer(tc);
		auto cid = state.world.trade_contract_get_commodity(tc);
		auto other = (buyer == player) ? seller : buyer;
		std::string good_name = text::produce_simple_string(state, state.world.commodity_get_name(cid));
		std::string msg;
		std::string mode_tag = state.world.trade_contract_get_is_one_time(tc) ? "[1 VEZ] " : "";
		if(proposer != player) {
			std::string role = (seller == other) ? "Te vende " : "Quiere comprarte ";
			msg = mode_tag + "De " + get_nation_display_name(state, other) + ": " + role + good_name + "\n";
		} else {
			std::string role = (buyer == player) ? "Pides comprar " : "Ofreces vender ";
			msg = mode_tag + "A " + get_nation_display_name(state, other) + ": " + role + good_name + " (Pendiente)\n";
		}
		std::string unit_lbl = state.world.trade_contract_get_is_one_time(tc) ? " uds @ " : "/dia @ ";
		msg += fmt_num1(state.world.trade_contract_get_amount(tc)) + unit_lbl
			+ fmt_mult(state.world.trade_contract_get_price_multiplier(tc));
		set_text(state, msg);
	}
};

class trade_offer_accept_btn : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Aceptar");
	}
	void on_update(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		bool can_acc = tc && state.local_player_nation && state.world.trade_contract_get_proposer(tc) != state.local_player_nation;
		disabled = !can_acc;
		set_visible(state, can_acc);
	}
	void button_action(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		if(tc && state.local_player_nation) {
			command::respond_trade_contract(state, state.local_player_nation, tc, true);
		}
	}
};

class trade_offer_reject_btn : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		if(tc && state.world.trade_contract_get_proposer(tc) == state.local_player_nation) {
			set_button_text(state, "Retirar");
		} else {
			set_button_text(state, "Rechazar");
		}
	}
	void button_action(sys::state& state) noexcept override {
		auto tc = retrieve<dcon::trade_contract_id>(state, parent);
		auto player = state.local_player_nation;
		if(!tc || !player) return;
		if(state.world.trade_contract_get_proposer(tc) == player) {
			command::cancel_trade_contract(state, player, tc);
		} else {
			command::respond_trade_contract(state, player, tc, false);
		}
	}
};

class trade_offer_row : public listbox_row_element_base<dcon::trade_contract_id> {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "row_good_icon") {
			return make_element_by_type<commodity_image>(state, id);
		} else if(name == "row_info") {
			return make_element_by_type<trade_offer_row_info>(state, id);
		} else if(name == "row_accept_btn") {
			return make_element_by_type<trade_offer_accept_btn>(state, id);
		} else if(name == "row_reject_btn") {
			return make_element_by_type<trade_offer_reject_btn>(state, id);
		}
		return nullptr;
	}
	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<dcon::commodity_id>()) {
			payload.emplace<dcon::commodity_id>(content ? state.world.trade_contract_get_commodity(content) : dcon::commodity_id{});
			return message_result::consumed;
		}
		return listbox_row_element_base<dcon::trade_contract_id>::get(state, payload);
	}
};

class contracts_pending_listbox : public listbox_element_base<trade_offer_row, dcon::trade_contract_id> {
protected:
	std::string_view get_row_element_name() override {
		return "alice_trade_offer_row";
	}
public:
	void on_update(sys::state& state) noexcept override {
		row_contents.clear();
		auto player = state.local_player_nation;
		if(player) {
			state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
				if(state.world.trade_contract_get_is_pending(id)
				&& (state.world.trade_contract_get_buyer(id) == player || state.world.trade_contract_get_seller(id) == player)) {
					row_contents.push_back(id);
				}
			});
		}
		update(state);
	}
};

class contracts_pending_window_t : public window_element_base {
public:
	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "offers_header") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			ptr->set_text(state, "Ofertas Bilaterales Pendientes");
			return ptr;
		} else if(name == "offers_col_labels") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			ptr->set_text(state, "Pais / Propuesta / Bien / Cantidad / Precio");
			return ptr;
		} else if(name == "offers_listbox") {
			return make_element_by_type<contracts_pending_listbox>(state, id);
		}
		return nullptr;
	}
};

struct signal_deal_set_mode {
	bool is_buy = true;
};
struct signal_deal_add_qty {
	float delta = 0.0f;
};
struct signal_deal_set_mult {
	float mult = 1.0f;
};
struct signal_deal_select_partner {
	dcon::nation_id nid{};
};
struct signal_deal_send_proposal {};
struct signal_deal_send_onetime {};

static void populate_partner_deal_tooltip(
	sys::state& state,
	ui::element_base* container,
	text::columnar_layout& contents,
	dcon::nation_id const& n,
	std::string /*fallback*/
) {
	auto params = retrieve<deal_popup_params>(state, container);
	auto player = state.local_player_nation;
	if(!n || !player || !params.cid) return;

	add_raw_tooltip_line(state, contents, get_nation_display_name(state, n), text::text_color::gold);
	auto bal = economy::get_nation_commodity_balance(state, n, params.cid);
	add_raw_tooltip_line(state, contents,
		"Prod: " + fmt_num1(bal.production)
		+ " | Dem: " + fmt_num1(bal.demand)
		+ " | Stock: " + fmt_num1(bal.stockpile));

	if(state.world.nation_get_is_player_controlled(n)) {
		add_raw_tooltip_line(state, contents, "Jugador humano: recibira la propuesta en su pestana Ofertas.", text::text_color::white);
		return;
	}
	auto ev = economy::evaluate_ai_trade_offer(state, n, player, params.cid, params.amount, params.price_multiplier, params.is_buy);
	auto fs = economy::get_nation_fiscal_status(state, n);
	if(ev.blocked_by_war_or_embargo) {
		add_raw_tooltip_line(state, contents, "Bloqueado por guerra o embargo.", text::text_color::red);
		return;
	}
	add_raw_tooltip_line(state, contents,
		std::string("Decision IA: ") + (ev.accepts ? "ACEPTA" : "RECHAZA") + " (Total " + fmt_num1(ev.total_score) + " / min +10.0)",
		ev.accepts ? text::text_color::green : text::text_color::red);
	add_raw_tooltip_line(state, contents, "  Relacion y alianzas: " + fmt_num1(ev.relation_score));
	add_raw_tooltip_line(state, contents, "  Oferta / Demanda: " + fmt_num1(ev.supply_score));
	add_raw_tooltip_line(state, contents, "  Precio (" + fmt_mult(params.price_multiplier) + "): " + fmt_num1(ev.price_score));
	add_raw_tooltip_line(state, contents, "  Situacion Fiscal: " + fmt_num1(ev.fiscal_score), text::text_color::yellow);
	add_raw_tooltip_line(state, contents, "Tesoro: " + text::format_money(fs.treasury) + " | Deuda: " + text::format_money(fs.total_debt));
	add_raw_tooltip_line(state, contents,
		"Desesperacion fiscal: " + std::to_string(int32_t(std::round(fs.desperation * 100.0f))) + "%"
		+ (fs.is_at_war ? " | En guerra" : "")
		+ (fs.is_bankrupt ? " | BANCARROTA" : ""));
}

static std::string partner_fiscal_short_label(economy::fiscal_status const& fs) {
	if(fs.is_bankrupt) return "Quiebra";
	if(fs.desperation >= 0.55f) return "Desesp.";
	if(fs.desperation >= 0.25f) return "Necesit.";
	if(fs.treasury > 50000.0f) return "Rico";
	return "Normal";
}

static table::column<dcon::nation_id> deal_col_nation = {
	.sortable = true,
	.header = "Pais",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto av = text::produce_simple_string(state, text::get_name(state, a));
		auto bv = text::produce_simple_string(state, text::get_name(state, b));
		if(av != bv) return av < bv;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto niid = state.world.nation_get_identity_from_identity_holder(id);
		auto ii = state.world.national_identity_get_identifying_int(niid);
		auto tag = nations::int_to_tag(ii);
		return "@" + tag + text::produce_simple_string(state, text::get_name(state, id));
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_nation",
	.header_definition_string = "deal_cell_nation",
	.has_tooltip = true
};

static table::column<dcon::nation_id> deal_col_prod_dem = {
	.sortable = true,
	.header = "Prod/Dem",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto params = retrieve<deal_popup_params>(state, container);
		auto ba = economy::get_nation_commodity_balance(state, a, params.cid);
		auto bb = economy::get_nation_commodity_balance(state, b, params.cid);
		float av = params.is_buy ? ba.production : ba.demand;
		float bv = params.is_buy ? bb.production : bb.demand;
		if(av != bv) return av > bv;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto params = retrieve<deal_popup_params>(state, container);
		auto bal = economy::get_nation_commodity_balance(state, id, params.cid);
		return text::format_float(params.is_buy ? bal.production : bal.demand, 1);
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_num",
	.header_definition_string = "deal_cell_num",
	.has_tooltip = true
};

static table::column<dcon::nation_id> deal_col_balance = {
	.sortable = true,
	.header = "Balance",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto params = retrieve<deal_popup_params>(state, container);
		auto ba = economy::get_nation_commodity_balance(state, a, params.cid);
		auto bb = economy::get_nation_commodity_balance(state, b, params.cid);
		float av = params.is_buy ? ba.surplus : std::max(0.0f, ba.demand - ba.production);
		float bv = params.is_buy ? bb.surplus : std::max(0.0f, bb.demand - bb.production);
		if(av != bv) return av > bv;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto params = retrieve<deal_popup_params>(state, container);
		auto bal = economy::get_nation_commodity_balance(state, id, params.cid);
		if(params.is_buy) {
			return (bal.surplus >= 0.0f ? "+" : "") + text::format_float(bal.surplus, 1);
		}
		float def = std::max(0.0f, bal.demand - bal.production);
		return text::format_float(def, 1);
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_num",
	.header_definition_string = "deal_cell_num",
	.has_tooltip = true
};

static table::column<dcon::nation_id> deal_col_stock = {
	.sortable = true,
	.header = "Stock",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto params = retrieve<deal_popup_params>(state, container);
		float av = economy::get_nation_commodity_balance(state, a, params.cid).stockpile;
		float bv = economy::get_nation_commodity_balance(state, b, params.cid).stockpile;
		if(av != bv) return av > bv;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto params = retrieve<deal_popup_params>(state, container);
		return text::format_float(economy::get_nation_commodity_balance(state, id, params.cid).stockpile, 1);
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_num",
	.header_definition_string = "deal_cell_num",
	.has_tooltip = true
};

static table::column<dcon::nation_id> deal_col_rel = {
	.sortable = true,
	.header = "Rel",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto player = state.local_player_nation;
		auto ra = state.world.get_diplomatic_relation_by_diplomatic_pair(a, player);
		auto rb = state.world.get_diplomatic_relation_by_diplomatic_pair(b, player);
		float av = ra ? state.world.diplomatic_relation_get_value(ra) : 0.0f;
		float bv = rb ? state.world.diplomatic_relation_get_value(rb) : 0.0f;
		if(av != bv) return av > bv;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto player = state.local_player_nation;
		auto r = state.world.get_diplomatic_relation_by_diplomatic_pair(id, player);
		int32_t rel = r ? int32_t(std::round(state.world.diplomatic_relation_get_value(r))) : 0;
		return (rel >= 0 ? "+" : "") + std::to_string(rel);
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_rel",
	.header_definition_string = "deal_cell_rel",
	.has_tooltip = true
};

static table::column<dcon::nation_id> deal_col_fiscal = {
	.sortable = true,
	.header = "Fiscal",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto fa = economy::get_nation_fiscal_status(state, a);
		auto fb = economy::get_nation_fiscal_status(state, b);
		if(fa.desperation != fb.desperation) return fa.desperation > fb.desperation;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto fs = economy::get_nation_fiscal_status(state, id);
		return partner_fiscal_short_label(fs);
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_fiscal",
	.header_definition_string = "deal_cell_fiscal",
	.has_tooltip = true
};

static table::column<dcon::nation_id> deal_col_decision = {
	.sortable = true,
	.header = "Decision",
	.compare = [](sys::state& state, element_base* container, dcon::nation_id a, dcon::nation_id b) {
		auto params = retrieve<deal_popup_params>(state, container);
		auto player = state.local_player_nation;
		auto ea = economy::evaluate_ai_trade_offer(state, a, player, params.cid, params.amount, params.price_multiplier, params.is_buy);
		auto eb = economy::evaluate_ai_trade_offer(state, b, player, params.cid, params.amount, params.price_multiplier, params.is_buy);
		if(ea.total_score != eb.total_score) return ea.total_score > eb.total_score;
		return a.index() < b.index();
	},
	.view = [](sys::state& state, element_base* container, dcon::nation_id id) {
		auto params = retrieve<deal_popup_params>(state, container);
		auto player = state.local_player_nation;
		auto seller = params.is_buy ? id : player;
		auto buyer = params.is_buy ? player : id;
		if(economy::trade_contract_exists_between(state, seller, buyer, params.cid)) {
			return std::string("Activo");
		}
		if(military::are_at_war(state, id, player) || economy::embargo_exists(state, id, player).combined) {
			return std::string("Bloqueado");
		}
		if(state.world.nation_get_is_player_controlled(id)) {
			return std::string("Jugador");
		}
		auto ev = economy::evaluate_ai_trade_offer(state, id, player, params.cid, params.amount, params.price_multiplier, params.is_buy);
		return std::string(ev.accepts ? "Acepta" : "Rechaza");
	},
	.update_tooltip = populate_partner_deal_tooltip,
	.cell_definition_string = "deal_cell_status",
	.header_definition_string = "deal_cell_status",
	.has_tooltip = true
};

template<bool IsBuy>
class deal_mode_btn : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto params = retrieve<deal_popup_params>(state, parent);
		bool active = (params.is_buy == IsBuy);
		set_button_text(state, IsBuy ? (active ? "[Comprar]" : "Comprar") : (active ? "[Vender]" : "Vender"));
	}
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_deal_set_mode{ IsBuy });
	}
};

template<int32_t Delta>
class deal_qty_btn : public button_element_base {
public:
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_deal_add_qty{ float(Delta) });
	}
};

template<int32_t MultPct>
class deal_mult_btn : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto params = retrieve<deal_popup_params>(state, parent);
		float target = float(MultPct) / 100.0f;
		bool active = std::abs(params.price_multiplier - target) < 0.01f;
		std::string lbl = fmt_mult(target);
		set_button_text(state, active ? ("[" + lbl + "]") : lbl);
	}
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_deal_set_mult{ float(MultPct) / 100.0f });
	}
};

class deal_world_market_btn : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Mercado Mundial");
	}
	void button_action(sys::state& state) noexcept override {
		auto params = retrieve<deal_popup_params>(state, parent);
		auto player = state.local_player_nation;
		if(!player || !params.cid) return;
		if(params.is_buy) {
			float cur_target = state.world.nation_get_stockpile_targets(player, params.cid);
			float new_target = std::max(params.amount, cur_target + params.amount);
			command::change_stockpile_settings(state, player, params.cid, new_target, false);
		} else {
			command::change_stockpile_settings(state, player, params.cid, 0.0f, true);
		}
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		add_raw_tooltip_line(state, contents, "Operar en Mercado Mundial (reserva estatal).", text::text_color::gold);
		add_raw_tooltip_line(state, contents, "Comprar: aumenta la meta de reserva estatal. Vender: libera reserva al mercado.");
		add_raw_tooltip_line(state, contents, "Nota: bienes militares estrategicos aun requieren un proveedor accesible.", text::text_color::yellow);
	}
};

class deal_send_onetime_btn : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto partner = retrieve<dcon::nation_id>(state, parent);
		auto params = retrieve<deal_popup_params>(state, parent);
		auto player = state.local_player_nation;
		if(!partner || partner == player || !params.cid || !player) {
			disabled = true;
			set_button_text(state, params.is_buy ? "Comprar 1 vez" : "Vender 1 vez");
			return;
		}
		if(military::are_at_war(state, partner, player) || economy::embargo_exists(state, partner, player).combined) {
			disabled = true;
			set_button_text(state, "Bloqueado");
			return;
		}
		disabled = false;
		set_button_text(state, params.is_buy ? "Comprar 1 vez" : "Vender 1 vez");
	}
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_deal_send_onetime{});
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto partner = retrieve<dcon::nation_id>(state, parent);
		auto params = retrieve<deal_popup_params>(state, parent);
		add_raw_tooltip_line(state, contents, "Transaccion unica (una sola vez, sin contrato diario).", text::text_color::gold);
		add_raw_tooltip_line(state, contents, "Si la IA acepta, el intercambio de dinero y bien ocurre al instante.");
		add_raw_tooltip_line(state, contents, "Si es jugador humano MP, la oferta unica llega a su pestana Ofertas.");
		if(params.cid) {
			auto player = state.local_player_nation;
			auto seller = params.is_buy ? (partner ? partner : player) : player;
			float base_p = seller ? economy::get_nation_commodity_balance(state, seller, params.cid).avg_price : state.world.commodity_get_median_price(params.cid);
			if(base_p <= 0.0f) base_p = std::max(1.0f, state.world.commodity_get_cost(params.cid));
			float unit_p = base_p * params.price_multiplier;
			float est_rel = economy::compute_trade_relation_gain(state, params.cid, params.amount, unit_p, params.price_multiplier, params.is_buy, 0u, true);
			add_raw_tooltip_line(state, contents, "Relacion estimada al completar: +" + fmt_num1(est_rel) + " (segun cantidad y precio)", text::text_color::green);
		}
	}
};

class deal_send_proposal_btn : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		auto partner = retrieve<dcon::nation_id>(state, parent);
		auto params = retrieve<deal_popup_params>(state, parent);
		auto player = state.local_player_nation;
		if(!partner || partner == player || !params.cid || !player) {
			disabled = true;
			set_button_text(state, "Elige pais");
			return;
		}
		auto seller = params.is_buy ? partner : player;
		auto buyer = params.is_buy ? player : partner;
		if(economy::trade_contract_exists_between(state, seller, buyer, params.cid)) {
			disabled = true;
			set_button_text(state, "Ya Activo");
			return;
		}
		if(military::are_at_war(state, partner, player) || economy::embargo_exists(state, partner, player).combined) {
			disabled = true;
			set_button_text(state, "Bloqueado");
			return;
		}
		disabled = false;
		set_button_text(state, params.is_buy ? "Pedir Diario" : "Ofrecer Diario");
	}
	void button_action(sys::state& state) noexcept override {
		send(state, parent, signal_deal_send_proposal{});
	}
	tooltip_behavior has_tooltip(sys::state& state) noexcept override {
		return tooltip_behavior::variable_tooltip;
	}
	void update_tooltip(sys::state& state, int32_t x, int32_t y, text::columnar_layout& contents) noexcept override {
		auto partner = retrieve<dcon::nation_id>(state, parent);
		auto params = retrieve<deal_popup_params>(state, parent);
		add_raw_tooltip_line(state, contents, "Contrato diario recurrente entre paises.", text::text_color::gold);
		if(params.cid) {
			auto player = state.local_player_nation;
			auto seller = params.is_buy ? (partner ? partner : player) : player;
			float base_p = seller ? economy::get_nation_commodity_balance(state, seller, params.cid).avg_price : state.world.commodity_get_median_price(params.cid);
			if(base_p <= 0.0f) base_p = std::max(1.0f, state.world.commodity_get_cost(params.cid));
			float unit_p = base_p * params.price_multiplier;
			float est_m0 = economy::compute_trade_relation_gain(state, params.cid, params.amount, unit_p, params.price_multiplier, params.is_buy, 0u, false);
			float est_3y = economy::compute_trade_relation_gain(state, params.cid, params.amount, unit_p, params.price_multiplier, params.is_buy, 1100u, false);
			add_raw_tooltip_line(state, contents,
				"Relacion estimada: +" + fmt_num1(est_m0) + "/mes inicial (hasta +" + fmt_num1(est_3y) + "/mes a los 3+ anos)",
				text::text_color::green);
		}
	}
};

class trade_deal_popup : public window_element_base {
public:
	deal_popup_params params{};
	dcon::nation_id selected_partner{};
	simple_text_element_base* title_txt = nullptr;
	simple_text_element_base* qty_txt = nullptr;
	simple_text_element_base* est_cost_txt = nullptr;
	simple_text_element_base* selected_partner_txt = nullptr;
	table::display<dcon::nation_id>* partner_table = nullptr;

	void open_for(sys::state& state, dcon::commodity_id c, bool is_buy) {
		params.cid = c;
		params.is_buy = is_buy;
		params.amount = 10.0f;
		params.price_multiplier = 1.0f;
		selected_partner = dcon::nation_id{};
		set_visible(state, true);
		if(parent) {
			parent->move_child_to_front(this);
		}
		impl_on_update(state);
	}

	void on_update(sys::state& state) noexcept override {
		if(partner_table && params.cid) {
			auto player = state.local_player_nation;
			partner_table->content.data.clear();
			bool still_valid = false;
			for(auto n : state.world.in_nation) {
				if(n.id == player || n.get_owned_province_count() == 0) {
					continue;
				}
				auto bal = economy::get_nation_commodity_balance(state, n.id, params.cid);
				if(params.is_buy) {
					if(bal.production > 0.01f || bal.stockpile > 0.5f) {
						partner_table->content.data.push_back(n.id);
						if(n.id == selected_partner) still_valid = true;
					}
				} else {
					if(bal.demand > 0.01f) {
						partner_table->content.data.push_back(n.id);
						if(n.id == selected_partner) still_valid = true;
					}
				}
			}
			if(!still_valid) {
				selected_partner = dcon::nation_id{};
			}
		}

		window_element_base::on_update(state);
		if(!params.cid) return;
		std::string good = text::produce_simple_string(state, state.world.commodity_get_name(params.cid));
		if(title_txt) {
			title_txt->set_text(state, (params.is_buy ? "Negociar Compra: " : "Negociar Venta: ") + good);
		}
		if(qty_txt) {
			qty_txt->set_text(state, "Cant: " + std::to_string(int32_t(std::round(params.amount))) + "/dia");
		}
		if(est_cost_txt) {
			float p = state.world.commodity_get_median_price(params.cid);
			if(p <= 0.0f) p = std::max(1.0f, state.world.commodity_get_cost(params.cid));
			float unit_p = p * params.price_multiplier;
			float day_total = unit_p * params.amount;
			est_cost_txt->set_text(state, "Precio: " + text::format_money(unit_p) + "/u | Total: " + text::format_money(day_total) + "/dia");
		}
		if(selected_partner_txt) {
			auto player = state.local_player_nation;
			if(!selected_partner || !player) {
				selected_partner_txt->set_text(state, "Haz clic en una fila de la tabla para seleccionar un pais...");
			} else {
				std::string pname = get_nation_display_name(state, selected_partner);
				if(state.world.nation_get_is_player_controlled(selected_partner)) {
					selected_partner_txt->set_text(state, "Seleccionado: " + pname + "\nJugador humano (recibira la propuesta en Ofertas)");
				} else {
					auto ev = economy::evaluate_ai_trade_offer(state, selected_partner, player, params.cid, params.amount, params.price_multiplier, params.is_buy);
					auto fs = economy::get_nation_fiscal_status(state, selected_partner);
					std::string dec = ev.blocked_by_war_or_embargo ? "BLOQUEADO" : (ev.accepts ? "ACEPTA" : "RECHAZA");
					selected_partner_txt->set_text(state,
						"Seleccionado: " + pname + " | IA: " + dec + " (" + fmt_num1(ev.total_score) + " pts)\n"
						+ "Fiscal: " + partner_fiscal_short_label(fs) + " (" + std::to_string(int32_t(std::round(fs.desperation * 100.0f)))
						+ "% desesp.) | Tesoro: " + text::format_money(fs.treasury));
				}
			}
		}
	}

	std::unique_ptr<element_base> make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept override {
		if(name == "popup_bg") {
			return make_element_by_type<image_element_base>(state, id);
		} else if(name == "close_button") {
			return make_element_by_type<generic_close_button>(state, id);
		} else if(name == "popup_good_icon") {
			return make_element_by_type<commodity_image>(state, id);
		} else if(name == "popup_title") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			title_txt = ptr.get();
			return ptr;
		} else if(name == "mode_buy_btn") {
			return make_element_by_type<deal_mode_btn<true>>(state, id);
		} else if(name == "mode_sell_btn") {
			return make_element_by_type<deal_mode_btn<false>>(state, id);
		} else if(name == "world_market_btn") {
			return make_element_by_type<deal_world_market_btn>(state, id);
		} else if(name == "qty_m5") {
			return make_element_by_type<deal_qty_btn<-5>>(state, id);
		} else if(name == "qty_m1") {
			return make_element_by_type<deal_qty_btn<-1>>(state, id);
		} else if(name == "qty_p1") {
			return make_element_by_type<deal_qty_btn<1>>(state, id);
		} else if(name == "qty_p5") {
			return make_element_by_type<deal_qty_btn<5>>(state, id);
		} else if(name == "qty_label") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			qty_txt = ptr.get();
			return ptr;
		} else if(name == "est_cost_label") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			est_cost_txt = ptr.get();
			return ptr;
		} else if(name == "mult_075") {
			return make_element_by_type<deal_mult_btn<75>>(state, id);
		} else if(name == "mult_100") {
			return make_element_by_type<deal_mult_btn<100>>(state, id);
		} else if(name == "mult_125") {
			return make_element_by_type<deal_mult_btn<125>>(state, id);
		} else if(name == "mult_150") {
			return make_element_by_type<deal_mult_btn<150>>(state, id);
		} else if(name == "sort_hint_label") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			ptr->set_text(state, "Clic columna: ordenar");
			return ptr;
		} else if(name == "partner_table") {
			std::vector<table::column<dcon::nation_id>> columns = {
				deal_col_nation,
				deal_col_prod_dem,
				deal_col_balance,
				deal_col_stock,
				deal_col_rel,
				deal_col_fiscal,
				deal_col_decision
			};
			auto ptr = make_element_by_type<table::display<dcon::nation_id>>(
				state,
				id,
				std::string("partner_table_body"),
				columns
			);
			partner_table = ptr.get();
			partner_table->content.sort_priority.push_back({ table::sort_order::ascending, uint8_t(2) });
			partner_table->row_callback = [](sys::state& state, ui::element_base* container, const dcon::nation_id& a) {
				send(state, container->parent, signal_deal_select_partner{ a });
			};
			return ptr;
		} else if(name == "selected_partner_label") {
			auto ptr = make_element_by_type<simple_text_element_base>(state, id);
			selected_partner_txt = ptr.get();
			return ptr;
		} else if(name == "send_onetime_btn") {
			return make_element_by_type<deal_send_onetime_btn>(state, id);
		} else if(name == "send_proposal_btn") {
			return make_element_by_type<deal_send_proposal_btn>(state, id);
		}
		return nullptr;
	}

	message_result get(sys::state& state, Cyto::Any& payload) noexcept override {
		if(payload.holds_type<dcon::commodity_id>()) {
			payload.emplace<dcon::commodity_id>(params.cid);
			return message_result::consumed;
		} else if(payload.holds_type<dcon::nation_id>()) {
			payload.emplace<dcon::nation_id>(selected_partner);
			return message_result::consumed;
		} else if(payload.holds_type<deal_popup_params>()) {
			payload.emplace<deal_popup_params>(params);
			return message_result::consumed;
		} else if(payload.holds_type<signal_deal_set_mode>()) {
			params.is_buy = any_cast<signal_deal_set_mode>(payload).is_buy;
			selected_partner = dcon::nation_id{};
			impl_on_update(state);
			return message_result::consumed;
		} else if(payload.holds_type<signal_deal_add_qty>()) {
			params.amount = std::clamp(params.amount + any_cast<signal_deal_add_qty>(payload).delta, 1.0f, 100.0f);
			impl_on_update(state);
			return message_result::consumed;
		} else if(payload.holds_type<signal_deal_set_mult>()) {
			params.price_multiplier = any_cast<signal_deal_set_mult>(payload).mult;
			impl_on_update(state);
			return message_result::consumed;
		} else if(payload.holds_type<signal_deal_select_partner>()) {
			selected_partner = any_cast<signal_deal_select_partner>(payload).nid;
			impl_on_update(state);
			return message_result::consumed;
		} else if(payload.holds_type<signal_deal_send_proposal>()) {
			auto player = state.local_player_nation;
			if(player && selected_partner && params.cid) {
				command::propose_trade_contract(state, player, selected_partner, params.cid, params.amount, params.price_multiplier, params.is_buy, false);
				impl_on_update(state);
			}
			return message_result::consumed;
		} else if(payload.holds_type<signal_deal_send_onetime>()) {
			auto player = state.local_player_nation;
			if(player && selected_partner && params.cid) {
				command::propose_trade_contract(state, player, selected_partner, params.cid, params.amount, params.price_multiplier, params.is_buy, true);
				impl_on_update(state);
			}
			return message_result::consumed;
		}
		return window_element_base::get(state, payload);
	}
};

class switch_to_global_button : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Mercado Mundial");
	}
	void button_action(sys::state& state) noexcept override {
		signal_global_table signal{};
		send<signal_global_table>(state, parent, signal);
	}
};

class switch_to_nation_button : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Mi Mercado");
	}
	void button_action(sys::state& state) noexcept override {
		signal_nation_table signal{};
		send<signal_nation_table>(state, parent, signal);
	}
};

class switch_to_contracts_button : public button_element_base {
public:
	void on_create(sys::state& state) noexcept override {
		button_element_base::on_create(state);
		set_button_text(state, "Contratos");
	}
	void button_action(sys::state& state) noexcept override {
		signal_contracts_table signal{};
		send<signal_contracts_table>(state, parent, signal);
	}
};

class switch_to_offers_button : public button_element_base {
public:
	void on_update(sys::state& state) noexcept override {
		int32_t incoming = 0;
		auto player = state.local_player_nation;
		if(player) {
			state.world.for_each_trade_contract([&](dcon::trade_contract_id id) {
				if(state.world.trade_contract_get_is_pending(id)
				&& state.world.trade_contract_get_proposer(id) != player
				&& (state.world.trade_contract_get_buyer(id) == player || state.world.trade_contract_get_seller(id) == player)) {
					++incoming;
				}
			});
		}
		set_button_text(state, "Ofertas (" + std::to_string(incoming) + ")");
	}
	void button_action(sys::state& state) noexcept override {
		signal_offers_table signal{};
		send<signal_offers_table>(state, parent, signal);
	}
};

void trade_window::on_create(sys::state& state) noexcept {
	window_element_base::on_create(state);

	auto ptr = make_element_by_type<trade_flow_window>(state, state.ui_state.defs_by_name.find(state.lookup_key("trade_flow"))->second.definition);
	trade_flow_win = ptr.get();
	add_child_to_front(std::move(ptr));

	auto popup_it = state.ui_state.defs_by_name.find(state.lookup_key("alice_trade_deal_popup"));
	if(popup_it != state.ui_state.defs_by_name.end()) {
		auto popup_ptr = make_element_by_type<trade_deal_popup>(state, popup_it->second.definition);
		deal_popup_win = popup_ptr.get();
		deal_popup_win->set_visible(state, false);
		add_child_to_front(std::move(popup_ptr));
	}

	set_visible(state, false);
}

std::unique_ptr<element_base> trade_window::make_child(sys::state& state, std::string_view name, dcon::gui_def_id id) noexcept {
	if(name == "main_bg") {
		return make_element_by_type<image_element_base>(state, id);
	} else if(name == "bg_trade") {
		return make_element_by_type<opaque_element_base>(state, id);
	} else if(name == "close_button") {
		return make_element_by_type<generic_close_button>(state, id);
	} else if(name == "commodity_table_nation") {
		std::vector<table::column<dcon::commodity_id>> columns = {
			trade_good_name_column,
			trade_good_player_price,
			trade_good_produced_nation,
			trade_good_consumed_nation,
			trade_good_player_stockpile_column,
			trade_good_player_gov_needs,
			trade_good_player_factory_needs,
			trade_good_player_pop_needs,
			trade_good_player_production_artisan
		};
		auto ptr = make_element_by_type<table::display<dcon::commodity_id>>(
			state,
			id,
			std::string("commodity_table_body"),
			columns
		);
		table_nation = ptr.get();
		table_nation->row_callback = [](sys::state& state, ui::element_base* container, const dcon::commodity_id& a) {
			trade_details_select_commodity payload{ a };
			send<trade_details_select_commodity>(state, container, payload);
			};
		state.world.for_each_commodity([&](dcon::commodity_id id) {
			table_nation->content.data.push_back(id);
		});
		table_nation->set_visible(state, true);
		return ptr;
	} else if(name == "commodity_table_global") {
		std::vector<table::column<dcon::commodity_id>> columns = {
			trade_good_name_column,
			trade_good_price_column,
			trade_good_supply_column,
			trade_good_demand_column,
			trade_good_balance_column,
			trade_good_market_stockpile_column,
			trade_good_production_rgo,
			trade_good_production_artisan,
			trade_good_production_factory,
		};
		auto ptr = make_element_by_type<table::display<dcon::commodity_id>>(
			state,
			id,
			std::string("commodity_table_body"),
			columns
		);
		table_global = ptr.get();
		table_global->row_callback = [](sys::state& state, ui::element_base* container, const dcon::commodity_id& a) {
			trade_details_select_commodity payload{ a };
			send<trade_details_select_commodity>(state, container, payload);
			};
		state.world.for_each_commodity([&](dcon::commodity_id id) {
			table_global->content.data.push_back(id);
		});
		table_global->set_visible(state, false);
		return ptr;
	} else if(name == "trade_good_global_stats") {
		std::vector<table::column<dcon::nation_id>> columns = {
			trade_table_nation_name, nation_price, nation_production, nation_demand, nation_consumption
		};
		auto ptr = make_element_by_type<table::display<dcon::nation_id>>(
			state,
			id,
			std::string("commodity_table_body"),
			columns
		);
		table_trade_good_stats = ptr.get();
		table_trade_good_stats->set_visible(state, false);
		state.world.for_each_nation([&](dcon::nation_id id) {
			table_trade_good_stats->content.data.push_back(id);
		});
		return ptr;
	} else if(name == "trade_good_markets_stats") {
		std::vector<table::column<dcon::market_id>> columns = {
			market_name,
			market_price,
			market_production, market_demand, market_consumption, market_stockpile,
			market_artisan_profit, market_artisan_score
		};
		auto ptr = make_element_by_type<table::display<dcon::market_id>>(
			state,
			id,
			std::string("commodity_table_body"),
			columns
		);
		table_trade_good_stats_market = ptr.get();
		table_trade_good_stats_market->set_visible(state, false);
		state.world.for_each_market([&](dcon::market_id id) {
			table_trade_good_stats_market->content.data.push_back(id);
		});
		return ptr;
	} else if(name == "contracts_active_window") {
		auto ptr = make_element_by_type<contracts_active_window_t>(state, id);
		contracts_active_win = ptr.get();
		contracts_active_win->set_visible(state, false);
		return ptr;
	} else if(name == "contracts_pending_window") {
		auto ptr = make_element_by_type<contracts_pending_window_t>(state, id);
		contracts_pending_win = ptr.get();
		contracts_pending_win->set_visible(state, false);
		return ptr;
	} else if(name == "market_table_global") {
		return make_element_by_type<switch_to_global_button>(state, id);
	} else if(name == "market_table_nation") {
		return make_element_by_type<switch_to_nation_button>(state, id);
	} else if(name == "market_table_trade_good_global") {
		return make_element_by_type<switch_to_contracts_button>(state, id);
	} else if(name == "market_table_trade_good_markets") {
		return make_element_by_type<switch_to_offers_button>(state, id);
	} else if(name == "trade_details") {
		auto ptr = make_element_by_type<trade_details_window>(state, id);
		details_win = ptr.get();
		return ptr;
	} else {
		return nullptr;
	}
}

void trade_window::on_update(sys::state& state) noexcept {
	table_trade_good_stats_market->content.data.clear();
	state.world.for_each_market([&](dcon::market_id id) {
		auto sid = state.world.market_get_zone_from_local_market(id);
		auto nid = state.world.state_instance_get_nation_from_state_ownership(sid);

		auto selected_nid = retrieve<dcon::nation_id>(state, this);

		if(selected_nid && selected_nid == nid)
			table_trade_good_stats_market->content.data.push_back(id);

		if(!selected_nid)
			table_trade_good_stats_market->content.data.push_back(id);
	});
}

message_result trade_window::get(sys::state& state, Cyto::Any& payload) noexcept {
	auto set_left_tab = [&](element_base* active) {
		if(table_nation) table_nation->set_visible(state, active == table_nation);
		if(table_global) table_global->set_visible(state, active == table_global);
		if(table_trade_good_stats) table_trade_good_stats->set_visible(state, active == table_trade_good_stats);
		if(table_trade_good_stats_market) table_trade_good_stats_market->set_visible(state, active == table_trade_good_stats_market);
		if(contracts_active_win) contracts_active_win->set_visible(state, active == contracts_active_win);
		if(contracts_pending_win) contracts_pending_win->set_visible(state, active == contracts_pending_win);
		if(active) active->impl_on_update(state);
	};

	// Special message rebroadcasted by the details button from the hierarchy
	if(payload.holds_type<signal_nation_table>()) {
		set_left_tab(table_nation);
		return message_result::consumed;
	} else if(payload.holds_type<signal_global_table>()) {
		set_left_tab(table_global);
		return message_result::consumed;
	} else if(payload.holds_type<signal_trade_good_table>()) {
		set_left_tab(table_trade_good_stats);
		return message_result::consumed;
	} else if(payload.holds_type<signal_trade_good_markets_table>()) {
		set_left_tab(table_trade_good_stats_market);
		return message_result::consumed;
	} else if(payload.holds_type<signal_contracts_table>()) {
		set_left_tab(contracts_active_win);
		return message_result::consumed;
	} else if(payload.holds_type<signal_offers_table>()) {
		set_left_tab(contracts_pending_win);
		return message_result::consumed;
	} else if(payload.holds_type<signal_open_deal_popup>()) {
		auto sig = any_cast<signal_open_deal_popup>(payload);
		if(deal_popup_win) {
			deal_popup_win->open_for(state, sig.cid, sig.is_buy);
		}
		return message_result::consumed;
	} else if(payload.holds_type<signal_open_dashboard>()) {
		if(!dashboard_win) {
			auto db = alice_ui::make_trade_dashboard_main(state);
			dashboard_win = db.get();
			state.ui_state.root->add_child_to_front(std::move(db));
		} else {
			bool next_vis = !dashboard_win->is_visible();
			dashboard_win->set_visible(state, next_vis);
			if(next_vis) {
				state.ui_state.root->move_child_to_front(dashboard_win);
				dashboard_win->impl_on_update(state);
			}
		}
		return message_result::consumed;
	} else if(payload.holds_type<dcon::commodity_id>()) {
		payload.emplace<dcon::commodity_id>(commodity_id);
		return message_result::consumed;
	} else if(payload.holds_type<trade_details_open_window>()) {
		commodity_id = any_cast<trade_details_open_window>(payload).commodity_id;
		trade_flow_win->set_visible(state, true);
		trade_flow_win->impl_on_update(state);
		return message_result::consumed;
	} else if(payload.holds_type<trade_details_select_commodity>()) {
		commodity_id = any_cast<trade_details_select_commodity>(payload).commodity_id;
		if(commodity_id)
			details_win->trade_amount = state.world.nation_get_stockpile_targets(state.local_player_nation, commodity_id);
		details_win->impl_on_update(state);
		return message_result::consumed;
	} else if(payload.holds_type<dcon::nation_id>()) {
		payload.emplace<dcon::nation_id>(state.local_player_nation);
		return message_result::consumed;
	}
	return message_result::unseen;
}

} // namespace ui
