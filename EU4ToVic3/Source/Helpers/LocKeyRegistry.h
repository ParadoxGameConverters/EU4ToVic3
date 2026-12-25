#ifndef LOC_KEY_REGISTRY_H
#define LOC_KEY_REGISTRY_H
#include "MurmurHash.h"
#include <cstdint>
#include <map>
#include <string>
#include <unordered_set>

namespace helpers
{
// Vic3 finds a text by the 32 bit MurmurHash3 of its key. Of two keys with the same hash it keeps one text and logs a
// "Localization key hash collision" ('sn_constitution' and 'R10' share 1606710141, so a converted R10 cost a ship its name).
//
// The loc keys the game has, and those we make, so that none of ours takes the place of another.
class LocKeyRegistry
{
  public:
	void addKey(const std::string& key) { hashes.insert(murmurHash(key)); }
	[[nodiscard]] bool isFree(const std::string& key) const { return !hashes.contains(murmurHash(key)); }

	// The key itself where it is free, otherwise the key with underscores until it is. The same key always comes back the same.
	std::string claim(const std::string& key)
	{
		if (const auto claimedItr = claimed.find(key); claimedItr != claimed.end())
			return claimedItr->second;
		std::string freeKey(key);
		while (!isFree(freeKey))
			freeKey += '_';
		addKey(freeKey);
		claimed.emplace(key, freeKey);
		return freeKey;
	}

  private:
	std::unordered_set<std::uint32_t> hashes;
	std::map<std::string, std::string> claimed;
};
} // namespace helpers

#endif // LOC_KEY_REGISTRY_H
