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

#ifndef SAMPLE_NATIVE_MODULE_POKER_SUITE_COMMON_H
#define SAMPLE_NATIVE_MODULE_POKER_SUITE_COMMON_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_api.h"

constexpr int REQUIRED_ARGS_ZERO = 0;
constexpr int REQUIRED_ARGS_ONE = 1;
constexpr int REQUIRED_ARGS_TWO = 2;
constexpr int REQUIRED_ARGS_THREE = 3;
constexpr int ARG_INDEX_ZERO = 0;
constexpr int ARG_INDEX_ONE = 1;
constexpr int ARG_INDEX_TWO = 2;

constexpr int POKER_MODULE_VERSION = 1;

constexpr int POKER_RANK_MIN = 2;
constexpr int POKER_RANK_TWO = 2;
constexpr int POKER_RANK_THREE = 3;
constexpr int POKER_RANK_FOUR = 4;
constexpr int POKER_RANK_FIVE = 5;
constexpr int POKER_RANK_SIX = 6;
constexpr int POKER_RANK_SEVEN = 7;
constexpr int POKER_RANK_EIGHT = 8;
constexpr int POKER_RANK_NINE = 9;
constexpr int POKER_RANK_TEN = 10;
constexpr int POKER_RANK_JACK = 11;
constexpr int POKER_RANK_QUEEN = 12;
constexpr int POKER_RANK_KING = 13;
constexpr int POKER_RANK_ACE = 14;
constexpr int POKER_RANK_MAX = 14;
constexpr int POKER_RANK_COUNT = 13;
constexpr int POKER_SUIT_COUNT = 4;
constexpr int POKER_DECK_SIZE = 52;
constexpr int POKER_HAND_SIZE = 5;
constexpr int POKER_MAX_CARDS = 32;
constexpr int POKER_MIN_CARD_COUNT = 1;
constexpr int POKER_CARD_MIN_LENGTH = 2;
constexpr int POKER_CARD_MAX_LENGTH = 3;
constexpr int POKER_WHEEL_STRAIGHT_HIGH = 5;
constexpr int POKER_STRAIGHT_RANK_SPAN = 4;
constexpr int POKER_ADJACENT_RANK_SPAN = 1;
constexpr int POKER_NO_RANK = 0;
constexpr int POKER_COUNT_ZERO = 0;
constexpr int POKER_COUNT_PAIR = 2;
constexpr int POKER_COUNT_TRIPS = 3;
constexpr int POKER_COUNT_QUADS = 4;
constexpr int POKER_TWO_PAIR_MIN = 2;

constexpr int POKER_SUIT_INDEX_NONE = -1;
constexpr int POKER_SUIT_INDEX_CLUBS = 0;
constexpr int POKER_SUIT_INDEX_DIAMONDS = 1;
constexpr int POKER_SUIT_INDEX_HEARTS = 2;
constexpr int POKER_SUIT_INDEX_SPADES = 3;
constexpr int POKER_SUIT_INDEX_FIRST = POKER_SUIT_INDEX_CLUBS;
constexpr int POKER_SUIT_INDEX_LAST = POKER_SUIT_INDEX_SPADES;

constexpr int POKER_DECK_INDEX_MIN = 0;
constexpr int POKER_DECK_INDEX_MAX = POKER_DECK_SIZE - 1;
constexpr int POKER_HOLE_CARDS_SIZE = 2;
constexpr int POKER_BLACKJACK_CARDS = 2;
constexpr int POKER_BLACKJACK_TARGET = 21;
constexpr int POKER_BLACKJACK_ACE_HARD = 1;
constexpr int POKER_BLACKJACK_FACE_VALUE = 10;
constexpr int POKER_BLACKJACK_SOFT_BONUS = 10;
constexpr int POKER_COMPARE_LESS = -1;
constexpr int POKER_COMPARE_EQUAL = 0;
constexpr int POKER_COMPARE_GREATER = 1;

constexpr size_t POKER_STRING_NUL_SIZE = 1;
constexpr size_t POKER_SINGLE_CHAR_TEXT_LENGTH = 1;
constexpr size_t POKER_ARRAY_INDEX_FIRST = 0;
constexpr size_t POKER_ARRAY_INDEX_SECOND = 1;
constexpr size_t POKER_ARRAY_INDEX_THIRD = 2;
constexpr size_t POKER_ARRAY_INDEX_FOURTH = 3;
constexpr size_t POKER_ARRAY_INDEX_LAST = 4;
constexpr size_t POKER_MAX_TEXT_LENGTH = 32;
constexpr uint32_t POKER_UINT32_INDEX_ZERO = 0;

constexpr char POKER_CHAR_LOWER_A = 'a';
constexpr char POKER_CHAR_LOWER_Z = 'z';
constexpr char POKER_CHAR_CASE_DELTA = 32;
constexpr char POKER_CHAR_DIGIT_ZERO = '0';
constexpr char POKER_CHAR_DIGIT_ONE = '1';
constexpr char POKER_CHAR_RANK_TWO = '2';
constexpr char POKER_CHAR_RANK_NINE = '9';
constexpr char POKER_CHAR_RANK_TEN = 'T';
constexpr char POKER_CHAR_RANK_JACK = 'J';
constexpr char POKER_CHAR_RANK_QUEEN = 'Q';
constexpr char POKER_CHAR_RANK_KING = 'K';
constexpr char POKER_CHAR_RANK_ACE = 'A';

// Single-character rank alphabet without the ten, whose card spellings are
// "T" and "10"; positions below POKER_RANK_CHARS_DIGIT_COUNT are the digits
// and the face letters behind them sit POKER_RANK_CHARS_FACE_OFFSET higher.
constexpr int POKER_RANK_CHARS_DIGIT_COUNT = 8;
constexpr int POKER_RANK_CHARS_FACE_OFFSET = 3;
const char* const POKER_RANK_CHARS = "23456789JQKA";
constexpr char POKER_SUIT_CLUBS = 'C';
constexpr char POKER_SUIT_DIAMONDS = 'D';
constexpr char POKER_SUIT_HEARTS = 'H';
constexpr char POKER_SUIT_SPADES = 'S';
constexpr char POKER_SUIT_NONE = '\0';

const char* const POKER_TEN_LABEL = "10";
const char* const POKER_EMPTY_SUIT_TEXT = "";
const char* const POKER_SUIT_NAMES[POKER_SUIT_COUNT] = { "clubs", "diamonds", "hearts", "spades" };
const char* const POKER_RANK_NAMES[POKER_RANK_COUNT] = {
    "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "jack", "queen", "king", "ace",
};

const char* const POKER_CATEGORY_HIGH_CARD = "high card";
const char* const POKER_CATEGORY_PAIR = "pair";
const char* const POKER_CATEGORY_TWO_PAIR = "two pair";
const char* const POKER_CATEGORY_THREE_OF_A_KIND = "three of a kind";
const char* const POKER_CATEGORY_STRAIGHT = "straight";
const char* const POKER_CATEGORY_FLUSH = "flush";
const char* const POKER_CATEGORY_FULL_HOUSE = "full house";
const char* const POKER_CATEGORY_FOUR_OF_A_KIND = "four of a kind";
const char* const POKER_CATEGORY_STRAIGHT_FLUSH = "straight flush";
const char* const POKER_CATEGORY_ROYAL_FLUSH = "royal flush";

const char* const POKER_HOLE_CATEGORY_PAIR = "pair";
const char* const POKER_HOLE_CATEGORY_SUITED = "suited";
const char* const POKER_HOLE_CATEGORY_OFFSUIT = "offsuit";

bool ExtractStringArg(napi_env env, napi_value value, std::string& result);
bool ExtractCardArg(napi_env env, napi_value value, std::string& result);
bool ExtractCardArrayArg(napi_env env, napi_value value, std::vector<std::string>& result);
bool ExtractInt32Arg(napi_env env, napi_value value, int32_t& result);
napi_value CreateStringValue(napi_env env, const std::string& text);
napi_value CreateInt32Value(napi_env env, int32_t value);
napi_value CreateBoolValue(napi_env env, bool value);
napi_value CreateStringArrayValue(napi_env env, const std::vector<std::string>& values);
napi_value CreateInt32ArrayValue(napi_env env, const std::vector<int32_t>& values);
char UpperAscii(char symbol);
bool ParseCard(const std::string& card, int32_t& rank, char& suit);
std::string RankToString(int32_t rank);
int32_t SuitIndexOf(char suit);
void RankCountsOf(const std::vector<std::string>& cards, std::vector<int32_t>& counts);
void SuitCountsOf(const std::vector<std::string>& cards, std::vector<int32_t>& counts);
void DistinctRanksDescOf(const std::vector<std::string>& cards, std::vector<int32_t>& ranks);
bool IsWheelSequence(const std::vector<int32_t>& ranks);
bool IsStraightSequence(const std::vector<int32_t>& ranks);
bool IsFlushCards(const std::vector<std::string>& cards);
int32_t HighestRankWithCount(const std::vector<int32_t>& counts, int32_t targetCount);
void RanksWithCountOf(const std::vector<int32_t>& counts, int32_t targetCount, std::vector<int32_t>& ranks);

napi_value CardRank(napi_env env, napi_callback_info info);
napi_value CardSuit(napi_env env, napi_callback_info info);
napi_value RankName(napi_env env, napi_callback_info info);
napi_value IsValidCard(napi_env env, napi_callback_info info);
napi_value IsFaceCard(napi_env env, napi_callback_info info);
napi_value CompareCards(napi_env env, napi_callback_info info);
napi_value HighCard(napi_env env, napi_callback_info info);
napi_value CountRank(napi_env env, napi_callback_info info);
napi_value CountPairsOfRanks(napi_env env, napi_callback_info info);
napi_value IsPair(napi_env env, napi_callback_info info);
napi_value IsThreeOfAKind(napi_env env, napi_callback_info info);
napi_value IsFourOfAKind(napi_env env, napi_callback_info info);
napi_value IsFullHouse(napi_env env, napi_callback_info info);
napi_value IsFlush(napi_env env, napi_callback_info info);
napi_value IsStraight(napi_env env, napi_callback_info info);
napi_value IsStraightFlush(napi_env env, napi_callback_info info);
napi_value IsRoyalFlush(napi_env env, napi_callback_info info);
napi_value HandCategory(napi_env env, napi_callback_info info);
napi_value SortedRanksDesc(napi_env env, napi_callback_info info);
napi_value DistinctRankCount(napi_env env, napi_callback_info info);
napi_value IsSuited(napi_env env, napi_callback_info info);
napi_value AceCount(napi_env env, napi_callback_info info);

napi_value DeckLabels(napi_env env, napi_callback_info info);
napi_value CardIndex(napi_env env, napi_callback_info info);
napi_value IndexToCard(napi_env env, napi_callback_info info);
napi_value SuitCounts(napi_env env, napi_callback_info info);
napi_value RankHistogram(napi_env env, napi_callback_info info);
napi_value TwoPairRanks(napi_env env, napi_callback_info info);
napi_value TripsRank(napi_env env, napi_callback_info info);
napi_value QuadsRank(napi_env env, napi_callback_info info);
napi_value FullHouseRanks(napi_env env, napi_callback_info info);
napi_value StraightHighCard(napi_env env, napi_callback_info info);
napi_value FlushSuit(napi_env env, napi_callback_info info);
napi_value IsWheelStraight(napi_env env, napi_callback_info info);
napi_value BroadwayCount(napi_env env, napi_callback_info info);
napi_value FaceCardCount(napi_env env, napi_callback_info info);
napi_value IsSuitedConnectors(napi_env env, napi_callback_info info);
napi_value IsPocketPair(napi_env env, napi_callback_info info);
napi_value HoleCardsCategory(napi_env env, napi_callback_info info);
napi_value CountSuitCards(napi_env env, napi_callback_info info);
napi_value CountCardsAboveRank(napi_env env, napi_callback_info info);
napi_value CountCardsBelowRank(napi_env env, napi_callback_info info);
napi_value BlackjackValue(napi_env env, napi_callback_info info);
napi_value IsBlackjack(napi_env env, napi_callback_info info);

napi_status RegisterPokerOpsFunctions(napi_env env, napi_value exports);

#endif // SAMPLE_NATIVE_MODULE_POKER_SUITE_COMMON_H
