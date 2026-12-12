#include "Conditions.h"
#include "ConditionCache.h"
#include "Utils.h"

namespace Conditions
{
	namespace
	{
		RE::TESForm* ResolveForm(const std::string& a_str)
		{
			if (a_str.empty()) {
				return nullptr;
			}

			const bool isFormID = a_str.starts_with("0x") || a_str.starts_with("0X");
			if (isFormID) {
				const auto splitID = Utils::String::Split(a_str, "~");
				if (splitID.size() > 2 || splitID.back().empty()) {
					return nullptr;
				}

				RE::FormID formID{};
				if (!Utils::String::ToNumber(std::string_view{ splitID.front() }.substr(2), formID, 16)) {
					return nullptr;
				}
				if (splitID.size() == 2) {
					const std::string& modName = splitID[1];
					return Utils::Game::LookupForm(formID, modName);
				} else {
					return RE::TESForm::LookupByID(formID);
				}
			}

			return RE::TESForm::LookupByEditorID(a_str);
		}

		template <typename T>
		Range<T> ResolveRange(std::string_view a_value)
		{
			constexpr Range<T> rangeInvalid{ std::numeric_limits<T>::max(), std::numeric_limits<T>::min() };

			if (!a_value.starts_with('(') || !a_value.ends_with(')')) {
				return rangeInvalid;
			}

			const auto inner = a_value.substr(1, a_value.size() - 2);
			const auto pos = inner.find('/');
			if (pos == std::string_view::npos) {
				return rangeInvalid;
			}

			Range<T> range;
			const auto lower = inner.substr(0, pos);
			const auto upper = inner.substr(pos + 1);
			if ((!lower.empty() && !Utils::String::ToNumber(lower, range.min)) ||
				(!upper.empty() && !Utils::String::ToNumber(upper, range.max))) {
				return rangeInvalid;
			}
			return range;
		}

		bool ParseBasicCondition(Condition& a_condition, ConditionType a_type, const std::string& a_value)
		{
			if (a_value.contains('=')) {
				return false;
			}

			switch (a_type) {
			case ConditionType::kAll:
			case ConditionType::kPlayer:
			case ConditionType::kNPC:
			case ConditionType::kFollower:
				return a_value.empty();
			case ConditionType::kID:
				a_condition.formValue = ResolveForm(a_value);
				return a_condition.formValue && a_condition.formValue->As<RE::TESNPC>();
			case ConditionType::kRace:
				a_condition.formValue = ResolveForm(a_value);
				return a_condition.formValue && a_condition.formValue->As<RE::TESRace>();
			case ConditionType::kFaction:
				a_condition.formValue = ResolveForm(a_value);
				a_condition.factionValue = a_condition.formValue ? a_condition.formValue->As<RE::TESFaction>() : nullptr;
				return a_condition.factionValue != nullptr;
			case ConditionType::kKeyword:
				a_condition.formValue = ResolveForm(a_value);
				a_condition.keywordValue = a_condition.formValue ? a_condition.formValue->As<RE::BGSKeyword>() : nullptr;
				return a_condition.keywordValue != nullptr;
			case ConditionType::kSex:
				if (a_value == "Male"sv) {
					a_condition.sexValue = RE::SEX::kMale;
				} else if (a_value == "Female"sv) {
					a_condition.sexValue = RE::SEX::kFemale;
				}
				return a_condition.sexValue != RE::SEX::kNone;
			case ConditionType::kLevel:
				a_condition.levelRange = ResolveRange<std::uint16_t>(a_value);
				return a_condition.levelRange.IsValid();
			default:
				return false;
			}
		}

		bool ParseGlobalCondition(Condition& a_condition)
		{
			switch (a_condition.type) {
			case ConditionType::kFollowerCount:
				a_condition.followerRange = ResolveRange<int>(a_condition.value);
				return a_condition.followerRange.IsValid();
			default:
				return false;
			}
		}

		bool ParseMultiLevelCondition(Condition& a_condition)
		{
			std::string_view entry = a_condition.value;
			if (entry.starts_with('-')) {
				a_condition.subNegated = true;
				entry.remove_prefix(1);
			}

			if (entry.empty()) {
				return false;
			}

			const auto pos = entry.find('=');
			auto subType = GetConditionType(entry.substr(0, pos));
			std::string value;
			if (pos != std::string_view::npos) {
				if (pos + 1 == entry.size()) {
					return false;
				}
				value = entry.substr(pos + 1);
				// Legacy Commanded=FormID/EditorID shorthand
			} else if (a_condition.type == ConditionType::kCommanded && subType == ConditionType::kNone && entry != GetConditionTypeName(ConditionType::kNone)) {
				subType = ConditionType::kID;
				value = entry;
			}

			if (GetConditionCategory(subType) != ConditionCategory::kBasic) {
				return false;
			}
			if (!ParseBasicCondition(a_condition, subType, value)) {
				return false;
			}
			a_condition.subType = subType;
			return true;
		}

		Condition ParseSingleCondition(std::string_view a_str)
		{
			const auto original = a_str;
			Condition condition;
			if (a_str.starts_with('-')) {
				condition.negated = true;
				a_str.remove_prefix(1);
			}

			const auto pos = a_str.find('=');
			condition.type = GetConditionType(a_str.substr(0, pos));
			if (pos != std::string_view::npos) {
				condition.value = a_str.substr(pos + 1);
			}

			bool valid = false;
			if (!condition.value.empty() || pos == std::string_view::npos) {
				switch (GetConditionCategory(condition.type)) {
				case ConditionCategory::kNone:
					break;
				case ConditionCategory::kBasic:
					valid = ParseBasicCondition(condition, condition.type, condition.value);
					break;
				case ConditionCategory::kGlobal:
					valid = ParseGlobalCondition(condition);
					break;
				case ConditionCategory::kMultiLevel:
					valid = ParseMultiLevelCondition(condition);
					break;
				default:
					break;
				}
			}

			if (valid) {
				return condition;
			} else {
				logger::warn("Invalid condition: {}", original);
				Condition invalid;
				invalid.value = original;
				return invalid;
			}
		}

		bool MatchBasicCondition(const Condition& a_condition, ConditionType a_type, const RE::Actor* a_actor)
		{
			if (!a_actor) {
				return false;
			}

			switch (a_type) {
			case ConditionType::kAll:
				return true;
			case ConditionType::kPlayer:
				return a_actor->IsPlayerRef();
			case ConditionType::kNPC:
				return !a_actor->IsPlayerRef();
			case ConditionType::kFollower:
				return a_actor->IsPlayerTeammate();
			case ConditionType::kID:
				return a_condition.formValue && a_actor->GetActorBase() == a_condition.formValue;
			case ConditionType::kRace:
				return a_condition.formValue && a_actor->GetRace() == a_condition.formValue;
			case ConditionType::kFaction:
				return a_condition.factionValue && a_actor->IsInFaction(a_condition.factionValue);
			case ConditionType::kKeyword:
				return a_condition.keywordValue && a_actor->HasKeyword(a_condition.keywordValue);
			case ConditionType::kSex:
				{
					const auto base = a_actor->GetActorBase();
					return base && base->GetSex() == a_condition.sexValue;
				}
			case ConditionType::kLevel:
				return a_condition.levelRange.IsValid() && a_condition.levelRange.Contains(a_actor->GetLevel());
			default:
				return false;
			}
		}

		bool MatchGlobalCondition(const Condition& a_condition)
		{
			switch (a_condition.type) {
			case ConditionType::kFollowerCount:
				return a_condition.followerRange.IsValid() && a_condition.followerRange.Contains(ConditionCache::GetFollowerCount());
			default:
				return false;
			}
		}

		bool MatchMultiLevelCondition(const Condition& a_condition, const RE::Actor* a_actor)
		{
			if (!a_actor) {
				return false;
			}

			bool result = false;

			switch (a_condition.type) {
			case ConditionType::kCommanded:
				{
					const auto commander = a_actor->GetCommandingActor();
					if (!commander) {
						return false;
					}
					result = MatchBasicCondition(a_condition, a_condition.subType, commander.get());
					break;
				}
			default:
				return false;
			}

			return a_condition.subNegated ? !result : result;
		}

		bool MatchSingleCondition(const Condition& a_condition, const RE::Actor* a_actor)
		{
			if (!a_actor) {
				return false;
			}

			bool result = false;

			switch (GetConditionCategory(a_condition.type)) {
			case ConditionCategory::kNone:
				return false;
			case ConditionCategory::kBasic:
				result = MatchBasicCondition(a_condition, a_condition.type, a_actor);
				break;
			case ConditionCategory::kGlobal:
				result = MatchGlobalCondition(a_condition);
				break;
			case ConditionCategory::kMultiLevel:
				if (GetConditionCategory(a_condition.subType) != ConditionCategory::kBasic) {
					return false;
				}
				result = MatchMultiLevelCondition(a_condition, a_actor);
				break;
			default:
				break;
			}

			return a_condition.negated ? !result : result;
		}

		void SerializeSingleCondition(const Condition& a_condition, std::string& a_result)
		{
			if (a_condition.type == ConditionType::kNone) {
				a_result += a_condition.value;
				return;
			}

			if (a_condition.negated) {
				a_result += '-';
			}

			const auto typeStr = GetConditionTypeName(a_condition.type);
			a_result += typeStr;

			if (!a_condition.value.empty()) {
				a_result += '=' + a_condition.value;
			}
		}
	}

	std::vector<Condition> ParseConditions(const std::string& a_entry)
	{
		std::vector<Condition> conditions;
		if (a_entry.empty()) {
			return conditions;
		}

		const auto parts = Utils::String::Split(a_entry, ",");
		for (const auto& part : parts) {
			conditions.push_back(ParseSingleCondition(part));
		}

		return conditions;
	}

	bool MatchConditions(const std::vector<Condition>& a_conditions, const RE::Actor* a_actor)
	{
		if (a_conditions.empty()) {
			return false;
		}

		for (const auto& condition : a_conditions) {
			if (!MatchSingleCondition(condition, a_actor)) {
				return false;
			}
		}

		return true;
	}

	std::string SerializeConditions(const std::vector<Condition>& a_conditions)
	{
		std::string result;

		bool first = true;
		for (const auto& condition : a_conditions) {
			if (!first) {
				result += ',';
			} else {
				first = false;
			}
			SerializeSingleCondition(condition, result);
		}

		return result;
	}
}
