#pragma once

namespace Utils
{
	namespace String
	{
		[[nodiscard]] std::string Trim(const std::string& a_str);
		[[nodiscard]] std::vector<std::string> Split(const std::string& a_str, std::string_view a_delimiter);
		[[nodiscard]] std::string ToLower(std::string_view a_str);

		template <typename T>
		[[nodiscard]] bool ToNumber(std::string_view a_str, T& a_value, int a_base = 10)
		{
			if (a_str.empty() || a_base < 2 || a_base > 36) {
				return false;
			}

			T value{};
			const auto begin = a_str.data();
			const auto end = begin + a_str.size();
			const auto result = std::from_chars(begin, end, value, a_base);
			if (result.ec != std::errc{} || result.ptr != end) {
				return false;
			}

			a_value = value;
			return true;
		}
	}
	
	namespace Game
	{
		[[nodiscard]] RE::TESForm* LookupForm(RE::FormID a_formID, std::string_view a_modName);
		[[nodiscard]] bool IsDamagingMagic(const RE::ActiveEffect* a_activeEffect);
		[[nodiscard]] int CalcFollowerCount();
	}
}
