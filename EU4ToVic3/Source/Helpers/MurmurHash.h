#ifndef MURMUR_HASH_H
#define MURMUR_HASH_H
#include <bit>
#include <cstdint>
#include <ranges>
#include <string_view>

namespace helpers
{
// 32 bit MurmurHash3 with seed 0. The same text always gives the same number, and similar texts give very different ones.
[[nodiscard]] inline std::uint32_t murmurHash(const std::string_view text)
{
	constexpr std::uint32_t first = 0xCC9E2D51U;
	constexpr std::uint32_t second = 0x1B873593U;
	// The little endian number in up to four bytes of the text.
	const auto wordAt = [text](const std::size_t start) {
		std::uint32_t word = 0;
		for (const char character: text.substr(start, 4) | std::views::reverse)
			word = word << 8U | static_cast<std::uint32_t>(static_cast<unsigned char>(character));
		return std::rotl(word * first, 15) * second;
	};

	std::uint32_t hash = 0;
	const auto whole = text.size() - text.size() % 4;
	for (std::size_t start = 0; start < whole; start += 4)
		hash = std::rotl(hash ^ wordAt(start), 13) * 5U + 0xE6546B64U;
	if (whole < text.size())
		hash ^= wordAt(whole);
	hash ^= static_cast<std::uint32_t>(text.size());
	hash ^= hash >> 16U;
	hash *= 0x85EBCA6BU;
	hash ^= hash >> 13U;
	hash *= 0xC2B2AE35U;
	return hash ^ hash >> 16U;
}
} // namespace helpers

#endif // MURMUR_HASH_H
