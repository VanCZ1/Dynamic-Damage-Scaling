#pragma once
#include "Utils.h"

namespace Conditions
{
	enum class ConditionCategory : std::uint8_t
	{
		kNone,
		kBasic,
		kGlobal,
		kMultiLevel,

		kTotal
	};

	enum class ConditionType : std::uint8_t
	{
		kNone,

		// Basic
		kAll,
		kPlayer,
		kNPC,
		kFollower,
		kID,
		kRace,
		kFaction,
		kKeyword,
		kSex,
		kLevel,

		// Global
		kFollowerCount,

		// Multi-level
		kCommanded,

		kTotal
	};

	inline constexpr auto ConditionTypeInfos = std::to_array<std::pair<std::string_view, ConditionCategory>>({
		{ "None"sv, ConditionCategory::kNone },
		{ "All"sv, ConditionCategory::kBasic },
		{ "Player"sv, ConditionCategory::kBasic },
		{ "NPC"sv, ConditionCategory::kBasic },
		{ "Follower"sv, ConditionCategory::kBasic },
		{ "ID"sv, ConditionCategory::kBasic },
		{ "Race"sv, ConditionCategory::kBasic },
		{ "Faction"sv, ConditionCategory::kBasic },
		{ "Keyword"sv, ConditionCategory::kBasic },
		{ "Sex"sv, ConditionCategory::kBasic },
		{ "Level"sv, ConditionCategory::kBasic },
		{ "FollowerCount"sv, ConditionCategory::kGlobal },
		{ "Commanded"sv, ConditionCategory::kMultiLevel }
	});
	static_assert(ConditionTypeInfos.size() == static_cast<std::size_t>(ConditionType::kTotal));

	inline constexpr ConditionCategory GetConditionCategory(ConditionType a_type)
	{
		const auto index = static_cast<std::size_t>(a_type);
		return index < ConditionTypeInfos.size() ? ConditionTypeInfos[index].second : ConditionCategory::kNone;
	}

	inline constexpr ConditionType GetConditionType(std::string_view a_str)
	{
		for (std::size_t i = 0; i < ConditionTypeInfos.size(); ++i) {
			if (ConditionTypeInfos[i].first == a_str) {
				return static_cast<ConditionType>(i);
			}
		}
		return ConditionType::kNone;
	}

	inline constexpr std::string_view GetConditionTypeName(ConditionType a_type)
	{
		return ConditionTypeInfos.at(static_cast<std::size_t>(a_type)).first;
	}

	template <typename T>
	struct Range
	{
		T min{ std::numeric_limits<T>::min() };
		T max{ std::numeric_limits<T>::max() };

		constexpr bool IsValid() const
		{
			return min <= max;
		}

		constexpr bool Contains(T a_value) const
		{
			return a_value >= min && a_value <= max;
		}
	};

	struct Condition
	{
		ConditionType type{ ConditionType::kNone };
		ConditionType subType{ ConditionType::kNone };
		std::string value;
		bool negated{ false };
		bool subNegated{ false };

		RE::TESForm* formValue{ nullptr };
		RE::TESFaction* factionValue{ nullptr };
		RE::BGSKeyword* keywordValue{ nullptr };
		RE::SEX sexValue{ RE::SEX::kNone };
		Range<std::uint16_t> levelRange;
		Range<int> followerRange;
	};

	std::vector<Condition> ParseConditions(const std::string& a_entry);
	bool MatchConditions(const std::vector<Condition>& a_conditions, const RE::Actor* a_actor);
	std::string SerializeConditions(const std::vector<Condition>& a_conditions);
}
