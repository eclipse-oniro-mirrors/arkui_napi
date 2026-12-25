/**
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_node_api.h"
#include "poker_suite_common.h"

// Uppercases one ASCII letter; every other character passes through.
char UpperAscii(char symbol)
{
    if (symbol >= POKER_CHAR_LOWER_A && symbol <= POKER_CHAR_LOWER_Z) {
        return static_cast<char>(symbol - POKER_CHAR_CASE_DELTA);
    }
    return symbol;
}

// Returns an uppercased copy of the input for case-insensitive card text.
static std::string UpperCopy(const std::string& input)
{
    std::string result = input;
    for (size_t i = 0; i < result.size(); ++i) {
        result[i] = UpperAscii(result[i]);
    }
    return result;
}

// Rank of a POKER_RANK_CHARS position: the digits map directly and the
// face letters sit three ranks higher because the ten is absent there.
static int32_t RankOfRankCharIndex(int32_t index)
{
    if (index < POKER_RANK_CHARS_DIGIT_COUNT) {
        return index + POKER_RANK_MIN;
    }
    return index + POKER_RANK_CHARS_FACE_OFFSET;
}

// Maps a single rank character to its rank value; the ten is 'T', and
// anything else yields POKER_NO_RANK.
static int32_t RankFromChar(char symbol)
{
    if (symbol == POKER_CHAR_RANK_TEN) {
        return POKER_RANK_TEN;
    }
    for (size_t i = 0; POKER_RANK_CHARS[i] != '\0'; ++i) {
        if (POKER_RANK_CHARS[i] == symbol) {
            return RankOfRankCharIndex(static_cast<int32_t>(i));
        }
    }
    return POKER_NO_RANK;
}

// Maps a rank value to its single-character label; the ten renders separately.
static char RankCharOf(int32_t rank)
{
    if (rank >= POKER_RANK_MIN && rank <= POKER_RANK_NINE) {
        return static_cast<char>(POKER_CHAR_DIGIT_ZERO + rank);
    }
    if (rank == POKER_RANK_JACK) {
        return POKER_CHAR_RANK_JACK;
    }
    if (rank == POKER_RANK_QUEEN) {
        return POKER_CHAR_RANK_QUEEN;
    }
    if (rank == POKER_RANK_KING) {
        return POKER_CHAR_RANK_KING;
    }
    return POKER_CHAR_RANK_ACE;
}

// Maps a suit character to its index; invalid suits yield POKER_SUIT_INDEX_NONE.
int32_t SuitIndexOf(char suit)
{
    if (suit == POKER_SUIT_CLUBS) {
        return POKER_SUIT_INDEX_CLUBS;
    }
    if (suit == POKER_SUIT_DIAMONDS) {
        return POKER_SUIT_INDEX_DIAMONDS;
    }
    if (suit == POKER_SUIT_HEARTS) {
        return POKER_SUIT_INDEX_HEARTS;
    }
    if (suit == POKER_SUIT_SPADES) {
        return POKER_SUIT_INDEX_SPADES;
    }
    return POKER_SUIT_INDEX_NONE;
}

// Parses a card label such as "AS", "TD" or "10H" into its rank value and
// suit character; lower- and uppercase input are both accepted.
bool ParseCard(const std::string& card, int32_t& rank, char& suit)
{
    rank = POKER_NO_RANK;
    suit = POKER_SUIT_NONE;

    std::string upper = UpperCopy(card);
    if (upper.size() < static_cast<size_t>(POKER_CARD_MIN_LENGTH) ||
        upper.size() > static_cast<size_t>(POKER_CARD_MAX_LENGTH)) {
        return false;
    }

    int32_t parsedRank = POKER_NO_RANK;
    if (upper.size() == static_cast<size_t>(POKER_CARD_MAX_LENGTH)) {
        bool isTen = upper[POKER_ARRAY_INDEX_FIRST] == POKER_CHAR_DIGIT_ONE &&
                     upper[POKER_ARRAY_INDEX_SECOND] == POKER_CHAR_DIGIT_ZERO;
        if (!isTen) {
            return false;
        }
        parsedRank = POKER_RANK_TEN;
    } else {
        parsedRank = RankFromChar(upper[POKER_ARRAY_INDEX_FIRST]);
        if (parsedRank == POKER_NO_RANK) {
            return false;
        }
    }

    char suitChar = upper[upper.size() - POKER_STRING_NUL_SIZE];
    if (SuitIndexOf(suitChar) == POKER_SUIT_INDEX_NONE) {
        return false;
    }

    rank = parsedRank;
    suit = suitChar;
    return true;
}

bool ExtractStringArg(napi_env env, napi_value value, std::string& result)
{
    napi_valuetype type = napi_undefined;
    NAPI_CALL_BASE(env, napi_typeof(env, value, &type), false);
    if (type != napi_string) {
        napi_throw_error(env, nullptr, "Argument must be a string");
        return false;
    }

    size_t length = 0;
    NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, nullptr, 0, &length), false);
    if (length > POKER_MAX_TEXT_LENGTH) {
        napi_throw_error(env, nullptr, "String exceeds maximum length");
        return false;
    }

    result.assign(length + POKER_STRING_NUL_SIZE, '\0');
    size_t copied = 0;
    NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, &result[0], length + POKER_STRING_NUL_SIZE, &copied),
                   false);
    result.resize(copied);
    return true;
}

// Reads a card label argument, validates its shape and stores the
// uppercased form, e.g. "as" -> "AS".
bool ExtractCardArg(napi_env env, napi_value value, std::string& result)
{
    std::string text;
    if (!ExtractStringArg(env, value, text)) {
        return false;
    }

    int32_t rank = POKER_NO_RANK;
    char suit = POKER_SUIT_NONE;
    if (!ParseCard(text, rank, suit)) {
        napi_throw_error(env, nullptr, "Card must be a rank and a suit, e.g. \"AS\" or \"10H\"");
        return false;
    }

    result = UpperCopy(text);
    return true;
}

// Reads a card array argument holding between 1 and 32 valid card labels.
bool ExtractCardArrayArg(napi_env env, napi_value value, std::vector<std::string>& result)
{
    bool isArray = false;
    NAPI_CALL_BASE(env, napi_is_array(env, value, &isArray), false);
    if (!isArray) {
        napi_throw_error(env, nullptr, "Argument must be a card array");
        return false;
    }

    uint32_t length = 0;
    NAPI_CALL_BASE(env, napi_get_array_length(env, value, &length), false);
    if (length < static_cast<uint32_t>(POKER_MIN_CARD_COUNT) || length > static_cast<uint32_t>(POKER_MAX_CARDS)) {
        napi_throw_error(env, nullptr, "Card array must hold between 1 and 32 cards");
        return false;
    }

    result.clear();
    result.reserve(length);
    for (uint32_t i = POKER_UINT32_INDEX_ZERO; i < length; ++i) {
        napi_value element = nullptr;
        NAPI_CALL_BASE(env, napi_get_element(env, value, i, &element), false);
        std::string card;
        if (!ExtractCardArg(env, element, card)) {
            return false;
        }
        result.push_back(card);
    }
    return true;
}

bool ExtractInt32Arg(napi_env env, napi_value value, int32_t& result)
{
    napi_valuetype type = napi_undefined;
    NAPI_CALL_BASE(env, napi_typeof(env, value, &type), false);
    if (type != napi_number) {
        napi_throw_error(env, nullptr, "Argument must be a number");
        return false;
    }

    int32_t number = 0;
    NAPI_CALL_BASE(env, napi_get_value_int32(env, value, &number), false);
    result = number;
    return true;
}

napi_value CreateStringValue(napi_env env, const std::string& text)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_string_utf8(env, text.c_str(), text.size(), &result));
    return result;
}

napi_value CreateInt32Value(napi_env env, int32_t value)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_int32(env, value, &result));
    return result;
}

napi_value CreateBoolValue(napi_env env, bool value)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_get_boolean(env, value, &result));
    return result;
}

napi_value CreateStringArrayValue(napi_env env, const std::vector<std::string>& values)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, values.size(), &result));
    for (size_t i = 0; i < values.size(); ++i) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_string_utf8(env, values[i].c_str(), values[i].size(), &element));
        NAPI_CALL(env, napi_set_element(env, result, static_cast<uint32_t>(i), element));
    }
    return result;
}

napi_value CreateInt32ArrayValue(napi_env env, const std::vector<int32_t>& values)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, values.size(), &result));
    for (size_t i = 0; i < values.size(); ++i) {
        napi_value element = CreateInt32Value(env, values[i]);
        NAPI_CALL(env, napi_set_element(env, result, static_cast<uint32_t>(i), element));
    }
    return result;
}

// Renders a rank value back to its label, e.g. 14 -> "A" and 10 -> "10".
std::string RankToString(int32_t rank)
{
    if (rank == POKER_RANK_TEN) {
        return POKER_TEN_LABEL;
    }
    return std::string(POKER_SINGLE_CHAR_TEXT_LENGTH, RankCharOf(rank));
}

// Counts the occurrences of every rank value, indexed by rank - POKER_RANK_MIN.
void RankCountsOf(const std::vector<std::string>& cards, std::vector<int32_t>& counts)
{
    counts.assign(static_cast<size_t>(POKER_RANK_COUNT), POKER_COUNT_ZERO);
    for (size_t i = 0; i < cards.size(); ++i) {
        int32_t rank = POKER_NO_RANK;
        char suit = POKER_SUIT_NONE;
        ParseCard(cards[i], rank, suit);
        ++counts[static_cast<size_t>(rank - POKER_RANK_MIN)];
    }
}

// Counts the occurrences of every suit, indexed by suit order C, D, H, S.
void SuitCountsOf(const std::vector<std::string>& cards, std::vector<int32_t>& counts)
{
    counts.assign(static_cast<size_t>(POKER_SUIT_COUNT), POKER_COUNT_ZERO);
    for (size_t i = 0; i < cards.size(); ++i) {
        int32_t rank = POKER_NO_RANK;
        char suit = POKER_SUIT_NONE;
        ParseCard(cards[i], rank, suit);
        ++counts[static_cast<size_t>(SuitIndexOf(suit))];
    }
}

// Collects all rank values of the cards, highest first.
static void SortedRanksDescOf(const std::vector<std::string>& cards, std::vector<int32_t>& ranks)
{
    ranks.clear();
    for (size_t i = 0; i < cards.size(); ++i) {
        int32_t rank = POKER_NO_RANK;
        char suit = POKER_SUIT_NONE;
        ParseCard(cards[i], rank, suit);
        ranks.push_back(rank);
    }
    std::sort(ranks.begin(), ranks.end());
    std::reverse(ranks.begin(), ranks.end());
}

// Collects the distinct rank values of the cards, highest first.
void DistinctRanksDescOf(const std::vector<std::string>& cards, std::vector<int32_t>& ranks)
{
    SortedRanksDescOf(cards, ranks);
    ranks.erase(std::unique(ranks.begin(), ranks.end()), ranks.end());
}

// True when the five descending distinct ranks are exactly the A-5-4-3-2 wheel.
bool IsWheelSequence(const std::vector<int32_t>& ranks)
{
    if (ranks.size() != static_cast<size_t>(POKER_HAND_SIZE)) {
        return false;
    }
    return ranks[POKER_ARRAY_INDEX_FIRST] == POKER_RANK_ACE &&
           ranks[POKER_ARRAY_INDEX_SECOND] == POKER_WHEEL_STRAIGHT_HIGH &&
           ranks[POKER_ARRAY_INDEX_THIRD] == POKER_RANK_FOUR && ranks[POKER_ARRAY_INDEX_FOURTH] == POKER_RANK_THREE &&
           ranks[POKER_ARRAY_INDEX_LAST] == POKER_RANK_TWO;
}

// True when the five descending distinct ranks run consecutively; the
// A-2-3-4-5 wheel also counts as a straight.
bool IsStraightSequence(const std::vector<int32_t>& ranks)
{
    if (ranks.size() != static_cast<size_t>(POKER_HAND_SIZE)) {
        return false;
    }
    if (ranks[POKER_ARRAY_INDEX_FIRST] - ranks.back() == POKER_STRAIGHT_RANK_SPAN) {
        return true;
    }
    return IsWheelSequence(ranks);
}

// True when every card of the hand shares one suit.
bool IsFlushCards(const std::vector<std::string>& cards)
{
    std::vector<int32_t> suitCounts;
    SuitCountsOf(cards, suitCounts);
    for (size_t i = 0; i < suitCounts.size(); ++i) {
        if (suitCounts[i] == static_cast<int32_t>(cards.size())) {
            return true;
        }
    }
    return false;
}

// Returns the highest rank whose count equals the target, or POKER_NO_RANK.
int32_t HighestRankWithCount(const std::vector<int32_t>& counts, int32_t targetCount)
{
    for (int32_t rank = POKER_RANK_MAX; rank >= POKER_RANK_MIN; --rank) {
        if (counts[static_cast<size_t>(rank - POKER_RANK_MIN)] == targetCount) {
            return rank;
        }
    }
    return POKER_NO_RANK;
}

// Collects the ranks whose count equals the target, highest first.
void RanksWithCountOf(const std::vector<int32_t>& counts, int32_t targetCount, std::vector<int32_t>& ranks)
{
    ranks.clear();
    for (int32_t rank = POKER_RANK_MAX; rank >= POKER_RANK_MIN; --rank) {
        if (counts[static_cast<size_t>(rank - POKER_RANK_MIN)] == targetCount) {
            ranks.push_back(rank);
        }
    }
}

// Maps a rank value to its long name, e.g. 14 -> "ace".
static std::string RankToName(int32_t rank)
{
    return POKER_RANK_NAMES[static_cast<size_t>(rank - POKER_RANK_MIN)];
}

napi_value CardRank(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: card");

    std::string card;
    if (!ExtractCardArg(env, argv[ARG_INDEX_ZERO], card)) {
        return nullptr;
    }

    int32_t rank = POKER_NO_RANK;
    char suit = POKER_SUIT_NONE;
    ParseCard(card, rank, suit);
    return CreateInt32Value(env, rank);
}

napi_value CardSuit(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: card");

    std::string card;
    if (!ExtractCardArg(env, argv[ARG_INDEX_ZERO], card)) {
        return nullptr;
    }

    int32_t rank = POKER_NO_RANK;
    char suit = POKER_SUIT_NONE;
    ParseCard(card, rank, suit);
    return CreateStringValue(env, POKER_SUIT_NAMES[static_cast<size_t>(SuitIndexOf(suit))]);
}

napi_value RankName(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: rank");

    int32_t rank = POKER_NO_RANK;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], rank)) {
        return nullptr;
    }
    NAPI_ASSERT(env, rank >= POKER_RANK_MIN && rank <= POKER_RANK_MAX, "Rank must be between 2 and 14");

    return CreateStringValue(env, RankToName(rank));
}

napi_value IsValidCard(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: card");

    std::string text;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], text)) {
        return nullptr;
    }

    int32_t rank = POKER_NO_RANK;
    char suit = POKER_SUIT_NONE;
    return CreateBoolValue(env, ParseCard(text, rank, suit));
}

napi_value IsFaceCard(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: card");

    std::string card;
    if (!ExtractCardArg(env, argv[ARG_INDEX_ZERO], card)) {
        return nullptr;
    }

    int32_t rank = POKER_NO_RANK;
    char suit = POKER_SUIT_NONE;
    ParseCard(card, rank, suit);
    bool isFace = rank >= POKER_RANK_JACK && rank <= POKER_RANK_KING;
    return CreateBoolValue(env, isFace);
}

napi_value CompareCards(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: firstCard, secondCard");

    std::string firstCard;
    std::string secondCard;
    if (!ExtractCardArg(env, argv[ARG_INDEX_ZERO], firstCard) ||
        !ExtractCardArg(env, argv[ARG_INDEX_ONE], secondCard)) {
        return nullptr;
    }

    int32_t firstRank = POKER_NO_RANK;
    int32_t secondRank = POKER_NO_RANK;
    char firstSuit = POKER_SUIT_NONE;
    char secondSuit = POKER_SUIT_NONE;
    ParseCard(firstCard, firstRank, firstSuit);
    ParseCard(secondCard, secondRank, secondSuit);
    if (firstRank > secondRank) {
        return CreateInt32Value(env, POKER_COMPARE_GREATER);
    }
    if (firstRank < secondRank) {
        return CreateInt32Value(env, POKER_COMPARE_LESS);
    }
    return CreateInt32Value(env, POKER_COMPARE_EQUAL);
}

napi_value HighCard(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> ranks;
    SortedRanksDescOf(cards, ranks);
    return CreateInt32Value(env, ranks.front());
}

napi_value CountRank(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cards, rank");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    int32_t rank = POKER_NO_RANK;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ONE], rank)) {
        return nullptr;
    }
    NAPI_ASSERT(env, rank >= POKER_RANK_MIN && rank <= POKER_RANK_MAX, "Rank must be between 2 and 14");

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    return CreateInt32Value(env, counts[static_cast<size_t>(rank - POKER_RANK_MIN)]);
}

napi_value CountPairsOfRanks(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    std::vector<int32_t> pairRanks;
    RanksWithCountOf(counts, POKER_COUNT_PAIR, pairRanks);
    return CreateInt32Value(env, static_cast<int32_t>(pairRanks.size()));
}

napi_value IsPair(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    int32_t pairRank = HighestRankWithCount(counts, POKER_COUNT_PAIR);
    return CreateBoolValue(env, pairRank != POKER_NO_RANK);
}

napi_value IsThreeOfAKind(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    int32_t tripsRank = HighestRankWithCount(counts, POKER_COUNT_TRIPS);
    return CreateBoolValue(env, tripsRank != POKER_NO_RANK);
}

napi_value IsFourOfAKind(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    int32_t quadsRank = HighestRankWithCount(counts, POKER_COUNT_QUADS);
    return CreateBoolValue(env, quadsRank != POKER_NO_RANK);
}

napi_value IsFullHouse(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    bool hasTrips = HighestRankWithCount(counts, POKER_COUNT_TRIPS) != POKER_NO_RANK;
    bool hasPair = HighestRankWithCount(counts, POKER_COUNT_PAIR) != POKER_NO_RANK;
    return CreateBoolValue(env, hasTrips && hasPair);
}

napi_value IsFlush(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, static_cast<int32_t>(cards.size()) == POKER_HAND_SIZE, "Flush requires exactly 5 cards");

    return CreateBoolValue(env, IsFlushCards(cards));
}

napi_value IsStraight(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, static_cast<int32_t>(cards.size()) == POKER_HAND_SIZE, "Straight requires exactly 5 cards");

    std::vector<int32_t> distinctRanks;
    DistinctRanksDescOf(cards, distinctRanks);
    return CreateBoolValue(env, IsStraightSequence(distinctRanks));
}

napi_value IsStraightFlush(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, static_cast<int32_t>(cards.size()) == POKER_HAND_SIZE, "Straight flush requires exactly 5 cards");

    std::vector<int32_t> distinctRanks;
    DistinctRanksDescOf(cards, distinctRanks);
    bool straight = IsStraightSequence(distinctRanks);
    bool flush = IsFlushCards(cards);
    return CreateBoolValue(env, straight && flush);
}

napi_value IsRoyalFlush(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, static_cast<int32_t>(cards.size()) == POKER_HAND_SIZE, "Royal flush requires exactly 5 cards");

    std::vector<int32_t> distinctRanks;
    DistinctRanksDescOf(cards, distinctRanks);
    bool straight = IsStraightSequence(distinctRanks);
    bool flush = IsFlushCards(cards);
    bool aceHigh = distinctRanks[POKER_ARRAY_INDEX_FIRST] == POKER_RANK_ACE &&
                   distinctRanks[POKER_ARRAY_INDEX_SECOND] == POKER_RANK_KING;
    return CreateBoolValue(env, straight && flush && aceHigh);
}

// Classifies a validated 5-card hand by its poker category.
static std::string CategoryOf(const std::vector<int32_t>& counts,
                              const std::vector<int32_t>& distinctRanks,
                              bool flush,
                              bool straight)
{
    if (straight && flush) {
        bool royal = distinctRanks[POKER_ARRAY_INDEX_FIRST] == POKER_RANK_ACE &&
                     distinctRanks[POKER_ARRAY_INDEX_SECOND] == POKER_RANK_KING;
        return royal ? POKER_CATEGORY_ROYAL_FLUSH : POKER_CATEGORY_STRAIGHT_FLUSH;
    }
    if (HighestRankWithCount(counts, POKER_COUNT_QUADS) != POKER_NO_RANK) {
        return POKER_CATEGORY_FOUR_OF_A_KIND;
    }
    bool hasTrips = HighestRankWithCount(counts, POKER_COUNT_TRIPS) != POKER_NO_RANK;
    bool hasPair = HighestRankWithCount(counts, POKER_COUNT_PAIR) != POKER_NO_RANK;
    if (hasTrips && hasPair) {
        return POKER_CATEGORY_FULL_HOUSE;
    }
    if (flush) {
        return POKER_CATEGORY_FLUSH;
    }
    if (straight) {
        return POKER_CATEGORY_STRAIGHT;
    }
    if (hasTrips) {
        return POKER_CATEGORY_THREE_OF_A_KIND;
    }
    std::vector<int32_t> pairRanks;
    RanksWithCountOf(counts, POKER_COUNT_PAIR, pairRanks);
    if (pairRanks.size() >= static_cast<size_t>(POKER_TWO_PAIR_MIN)) {
        return POKER_CATEGORY_TWO_PAIR;
    }
    if (!pairRanks.empty()) {
        return POKER_CATEGORY_PAIR;
    }
    return POKER_CATEGORY_HIGH_CARD;
}

napi_value HandCategory(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, static_cast<int32_t>(cards.size()) == POKER_HAND_SIZE, "Hand category requires exactly 5 cards");

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    std::vector<int32_t> distinctRanks;
    DistinctRanksDescOf(cards, distinctRanks);
    bool flush = IsFlushCards(cards);
    bool straight = IsStraightSequence(distinctRanks);
    return CreateStringValue(env, CategoryOf(counts, distinctRanks, flush, straight));
}

napi_value SortedRanksDesc(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> ranks;
    SortedRanksDescOf(cards, ranks);
    return CreateInt32ArrayValue(env, ranks);
}

napi_value DistinctRankCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> distinctRanks;
    DistinctRanksDescOf(cards, distinctRanks);
    return CreateInt32Value(env, static_cast<int32_t>(distinctRanks.size()));
}

napi_value IsSuited(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    return CreateBoolValue(env, IsFlushCards(cards));
}

napi_value AceCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    RankCountsOf(cards, counts);
    return CreateInt32Value(env, counts[static_cast<size_t>(POKER_RANK_ACE - POKER_RANK_MIN)]);
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("cardRank", CardRank),
        DECLARE_NAPI_FUNCTION("cardSuit", CardSuit),
        DECLARE_NAPI_FUNCTION("rankName", RankName),
        DECLARE_NAPI_FUNCTION("isValidCard", IsValidCard),
        DECLARE_NAPI_FUNCTION("isFaceCard", IsFaceCard),
        DECLARE_NAPI_FUNCTION("compareCards", CompareCards),
        DECLARE_NAPI_FUNCTION("highCard", HighCard),
        DECLARE_NAPI_FUNCTION("countRank", CountRank),
        DECLARE_NAPI_FUNCTION("countPairsOfRanks", CountPairsOfRanks),
        DECLARE_NAPI_FUNCTION("isPair", IsPair),
        DECLARE_NAPI_FUNCTION("isThreeOfAKind", IsThreeOfAKind),
        DECLARE_NAPI_FUNCTION("isFourOfAKind", IsFourOfAKind),
        DECLARE_NAPI_FUNCTION("isFullHouse", IsFullHouse),
        DECLARE_NAPI_FUNCTION("isFlush", IsFlush),
        DECLARE_NAPI_FUNCTION("isStraight", IsStraight),
        DECLARE_NAPI_FUNCTION("isStraightFlush", IsStraightFlush),
        DECLARE_NAPI_FUNCTION("isRoyalFlush", IsRoyalFlush),
        DECLARE_NAPI_FUNCTION("handCategory", HandCategory),
        DECLARE_NAPI_FUNCTION("sortedRanksDesc", SortedRanksDesc),
        DECLARE_NAPI_FUNCTION("distinctRankCount", DistinctRankCount),
        DECLARE_NAPI_FUNCTION("isSuited", IsSuited),
        DECLARE_NAPI_FUNCTION("aceCount", AceCount),
    };
    NAPI_CALL(env, napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc));
    NAPI_CALL_BASE(env, RegisterPokerOpsFunctions(env, exports), nullptr);
    return exports;
}
EXTERN_C_END

static napi_module pokerSuiteModule = {
    .nm_version = POKER_MODULE_VERSION,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "pokerSuite",
    .nm_priv = ((void*)0),
    .reserved = { 0 },
};

extern "C" __attribute__((constructor)) void PokerSuiteRegisterModule(void)
{
    napi_module_register(&pokerSuiteModule);
}
