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

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_node_api.h"
#include "poker_suite_common.h"

// Maps a suit index back to its character, e.g. 3 -> "S".
static char SuitCharOf(int32_t suitIndex)
{
    if (suitIndex == POKER_SUIT_INDEX_SPADES) {
        return POKER_SUIT_SPADES;
    }
    if (suitIndex == POKER_SUIT_INDEX_HEARTS) {
        return POKER_SUIT_HEARTS;
    }
    if (suitIndex == POKER_SUIT_INDEX_DIAMONDS) {
        return POKER_SUIT_DIAMONDS;
    }
    return POKER_SUIT_CLUBS;
}

// Reads a single-character suit argument such as "S"; case is ignored.
static bool ExtractSuitCharArg(napi_env env, napi_value value, char& suit)
{
    std::string text;
    if (!ExtractStringArg(env, value, text)) {
        return false;
    }
    if (text.size() != POKER_SINGLE_CHAR_TEXT_LENGTH) {
        napi_throw_error(env, nullptr, "Suit must be a single character C, D, H or S");
        return false;
    }

    char upper = UpperAscii(text[POKER_ARRAY_INDEX_FIRST]);
    if (SuitIndexOf(upper) == POKER_SUIT_INDEX_NONE) {
        napi_throw_error(env, nullptr, "Suit must be a single character C, D, H or S");
        return false;
    }

    suit = upper;
    return true;
}

// Point value of one card: aces count 1, jacks, queens, kings and tens count 10.
static int32_t BlackjackCardValue(int32_t rank)
{
    if (rank == POKER_RANK_ACE) {
        return POKER_BLACKJACK_ACE_HARD;
    }
    if (rank >= POKER_RANK_JACK) {
        return POKER_BLACKJACK_FACE_VALUE;
    }
    return rank;
}

// Totals a card list for the blackjack rules: the hard total counts every
// ace as 1, the soft total promotes exactly one ace to 11.
static void BlackjackTotals(const std::vector<std::string>& cards, int32_t& softTotal, int32_t& hardTotal)
{
    hardTotal = POKER_COUNT_ZERO;
    int32_t aceCount = POKER_COUNT_ZERO;
    for (size_t i = 0; i < cards.size(); ++i) {
        int32_t rank = POKER_NO_RANK;
        char suit = POKER_SUIT_NONE;
        ParseCard(cards[i], rank, suit);
        hardTotal += BlackjackCardValue(rank);
        if (rank == POKER_RANK_ACE) {
            ++aceCount;
        }
    }

    softTotal = hardTotal;
    if (aceCount > POKER_COUNT_ZERO) {
        softTotal += POKER_BLACKJACK_SOFT_BONUS;
    }
}

// Lists the 52 card labels suit by suit, ranks 2..A inside each suit.
napi_value DeckLabels(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ZERO;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));

    std::vector<std::string> labels;
    labels.reserve(static_cast<size_t>(POKER_DECK_SIZE));
    for (int32_t suitIndex = POKER_SUIT_INDEX_FIRST; suitIndex <= POKER_SUIT_INDEX_LAST; ++suitIndex) {
        for (int32_t rank = POKER_RANK_MIN; rank <= POKER_RANK_MAX; ++rank) {
            labels.push_back(RankToString(rank) + SuitCharOf(suitIndex));
        }
    }
    return CreateStringArrayValue(env, labels);
}

// Returns the deck position of a card, consistent with deckLabels.
napi_value CardIndex(napi_env env, napi_callback_info info)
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
    int32_t suitOffset = SuitIndexOf(suit) * POKER_RANK_COUNT;
    return CreateInt32Value(env, suitOffset + rank - POKER_RANK_MIN);
}

// Returns the card label at a deck position, consistent with deckLabels.
napi_value IndexToCard(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: index");

    int32_t index = POKER_NO_RANK;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], index)) {
        return nullptr;
    }
    NAPI_ASSERT(env, index >= POKER_DECK_INDEX_MIN && index <= POKER_DECK_INDEX_MAX,
                "Deck index must be between 0 and 51");

    int32_t suitIndex = index / POKER_RANK_COUNT;
    int32_t rank = POKER_RANK_MIN + index % POKER_RANK_COUNT;
    return CreateStringValue(env, RankToString(rank) + SuitCharOf(suitIndex));
}

// Counts the occurrences of every suit as clubs, diamonds, hearts, spades.
napi_value SuitCounts(napi_env env, napi_callback_info info)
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
    SuitCountsOf(cards, counts);
    return CreateInt32ArrayValue(env, counts);
}

// Counts the occurrences of every rank value, indexed by rank 2..14.
napi_value RankHistogram(napi_env env, napi_callback_info info)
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
    return CreateInt32ArrayValue(env, counts);
}

// Lists the ranks that hold exactly two cards, highest first; fewer than
// two such ranks yield an empty array.
napi_value TwoPairRanks(napi_env env, napi_callback_info info)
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
    if (pairRanks.size() < static_cast<size_t>(POKER_TWO_PAIR_MIN)) {
        pairRanks.clear();
    }
    return CreateInt32ArrayValue(env, pairRanks);
}

// Returns the highest rank held exactly three times, or POKER_NO_RANK.
napi_value TripsRank(napi_env env, napi_callback_info info)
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
    return CreateInt32Value(env, HighestRankWithCount(counts, POKER_COUNT_TRIPS));
}

// Returns the rank held exactly four times, or POKER_NO_RANK.
napi_value QuadsRank(napi_env env, napi_callback_info info)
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
    return CreateInt32Value(env, HighestRankWithCount(counts, POKER_COUNT_QUADS));
}

// Returns the trips rank and the pair rank of a full house, in that order.
napi_value FullHouseRanks(napi_env env, napi_callback_info info)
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
    int32_t pairRank = HighestRankWithCount(counts, POKER_COUNT_PAIR);
    NAPI_ASSERT(env, tripsRank != POKER_NO_RANK && pairRank != POKER_NO_RANK,
                "Full house requires three of a kind and a pair");

    std::vector<int32_t> ranks;
    ranks.push_back(tripsRank);
    ranks.push_back(pairRank);
    return CreateInt32ArrayValue(env, ranks);
}

// Returns the high rank of a straight; the A-2-3-4-5 wheel is high at 5.
napi_value StraightHighCard(napi_env env, napi_callback_info info)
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
    if (!IsStraightSequence(distinctRanks)) {
        return CreateInt32Value(env, POKER_NO_RANK);
    }
    if (IsWheelSequence(distinctRanks)) {
        return CreateInt32Value(env, POKER_WHEEL_STRAIGHT_HIGH);
    }
    return CreateInt32Value(env, distinctRanks.front());
}

// Returns the suit character of a flush, or "" when the hand is no flush.
napi_value FlushSuit(napi_env env, napi_callback_info info)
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

    if (!IsFlushCards(cards)) {
        return CreateStringValue(env, POKER_EMPTY_SUIT_TEXT);
    }

    int32_t rank = POKER_NO_RANK;
    char suit = POKER_SUIT_NONE;
    ParseCard(cards[POKER_ARRAY_INDEX_FIRST], rank, suit);
    return CreateStringValue(env, std::string(POKER_SINGLE_CHAR_TEXT_LENGTH, suit));
}

// True when the five cards are exactly the A-2-3-4-5 wheel.
napi_value IsWheelStraight(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, static_cast<int32_t>(cards.size()) == POKER_HAND_SIZE, "Wheel requires exactly 5 cards");

    std::vector<int32_t> distinctRanks;
    DistinctRanksDescOf(cards, distinctRanks);
    return CreateBoolValue(env, IsWheelSequence(distinctRanks));
}

// Counts the ten, jack, queen, king and ace cards of the list.
napi_value BroadwayCount(napi_env env, napi_callback_info info)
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
    int32_t count = POKER_COUNT_ZERO;
    for (int32_t rank = POKER_RANK_TEN; rank <= POKER_RANK_MAX; ++rank) {
        count += counts[static_cast<size_t>(rank - POKER_RANK_MIN)];
    }
    return CreateInt32Value(env, count);
}

// Counts the jack, queen and king cards of the list.
napi_value FaceCardCount(napi_env env, napi_callback_info info)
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
    int32_t count = POKER_COUNT_ZERO;
    for (int32_t rank = POKER_RANK_JACK; rank <= POKER_RANK_KING; ++rank) {
        count += counts[static_cast<size_t>(rank - POKER_RANK_MIN)];
    }
    return CreateInt32Value(env, count);
}

// True when two hole cards share a suit and sit on neighboring ranks.
napi_value IsSuitedConnectors(napi_env env, napi_callback_info info)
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
    bool sameSuit = firstSuit == secondSuit;
    int32_t rankDelta = firstRank > secondRank ? firstRank - secondRank : secondRank - firstRank;
    return CreateBoolValue(env, sameSuit && rankDelta == POKER_ADJACENT_RANK_SPAN);
}

// True when two hole cards share one rank.
napi_value IsPocketPair(napi_env env, napi_callback_info info)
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
    return CreateBoolValue(env, firstRank == secondRank);
}

// Classifies two hole cards as pair, suited or offsuit.
napi_value HoleCardsCategory(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: hole cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, cards.size() == static_cast<size_t>(POKER_HOLE_CARDS_SIZE),
                "Hole cards must contain exactly 2 cards");

    int32_t firstRank = POKER_NO_RANK;
    int32_t secondRank = POKER_NO_RANK;
    char firstSuit = POKER_SUIT_NONE;
    char secondSuit = POKER_SUIT_NONE;
    ParseCard(cards[POKER_ARRAY_INDEX_FIRST], firstRank, firstSuit);
    ParseCard(cards[POKER_ARRAY_INDEX_SECOND], secondRank, secondSuit);
    if (firstRank == secondRank) {
        return CreateStringValue(env, POKER_HOLE_CATEGORY_PAIR);
    }
    if (firstSuit == secondSuit) {
        return CreateStringValue(env, POKER_HOLE_CATEGORY_SUITED);
    }
    return CreateStringValue(env, POKER_HOLE_CATEGORY_OFFSUIT);
}

// Counts the cards of one suit, e.g. suit "S".
napi_value CountSuitCards(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cards, suit");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    char suit = POKER_SUIT_NONE;
    if (!ExtractSuitCharArg(env, argv[ARG_INDEX_ONE], suit)) {
        return nullptr;
    }

    std::vector<int32_t> counts;
    SuitCountsOf(cards, counts);
    return CreateInt32Value(env, counts[static_cast<size_t>(SuitIndexOf(suit))]);
}

// Counts the cards ranked strictly above the given rank.
napi_value CountCardsAboveRank(napi_env env, napi_callback_info info)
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

    int32_t count = POKER_COUNT_ZERO;
    for (size_t i = 0; i < cards.size(); ++i) {
        int32_t cardRank = POKER_NO_RANK;
        char suit = POKER_SUIT_NONE;
        ParseCard(cards[i], cardRank, suit);
        if (cardRank > rank) {
            ++count;
        }
    }
    return CreateInt32Value(env, count);
}

// Counts the cards ranked strictly below the given rank.
napi_value CountCardsBelowRank(napi_env env, napi_callback_info info)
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

    int32_t count = POKER_COUNT_ZERO;
    for (size_t i = 0; i < cards.size(); ++i) {
        int32_t cardRank = POKER_NO_RANK;
        char suit = POKER_SUIT_NONE;
        ParseCard(cards[i], cardRank, suit);
        if (cardRank < rank) {
            ++count;
        }
    }
    return CreateInt32Value(env, count);
}

// Returns the soft and hard blackjack totals of a card list, in that order.
napi_value BlackjackValue(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }

    int32_t softTotal = POKER_COUNT_ZERO;
    int32_t hardTotal = POKER_COUNT_ZERO;
    BlackjackTotals(cards, softTotal, hardTotal);
    std::vector<int32_t> totals;
    totals.push_back(softTotal);
    totals.push_back(hardTotal);
    return CreateInt32ArrayValue(env, totals);
}

// True when two cards reach the soft blackjack total of 21.
napi_value IsBlackjack(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cards");

    std::vector<std::string> cards;
    if (!ExtractCardArrayArg(env, argv[ARG_INDEX_ZERO], cards)) {
        return nullptr;
    }
    NAPI_ASSERT(env, cards.size() == static_cast<size_t>(POKER_BLACKJACK_CARDS), "Blackjack requires exactly 2 cards");

    int32_t softTotal = POKER_COUNT_ZERO;
    int32_t hardTotal = POKER_COUNT_ZERO;
    BlackjackTotals(cards, softTotal, hardTotal);
    return CreateBoolValue(env, softTotal == POKER_BLACKJACK_TARGET);
}

napi_status RegisterPokerOpsFunctions(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("deckLabels", DeckLabels),
        DECLARE_NAPI_FUNCTION("cardIndex", CardIndex),
        DECLARE_NAPI_FUNCTION("indexToCard", IndexToCard),
        DECLARE_NAPI_FUNCTION("suitCounts", SuitCounts),
        DECLARE_NAPI_FUNCTION("rankHistogram", RankHistogram),
        DECLARE_NAPI_FUNCTION("twoPairRanks", TwoPairRanks),
        DECLARE_NAPI_FUNCTION("tripsRank", TripsRank),
        DECLARE_NAPI_FUNCTION("quadsRank", QuadsRank),
        DECLARE_NAPI_FUNCTION("fullHouseRanks", FullHouseRanks),
        DECLARE_NAPI_FUNCTION("straightHighCard", StraightHighCard),
        DECLARE_NAPI_FUNCTION("flushSuit", FlushSuit),
        DECLARE_NAPI_FUNCTION("isWheelStraight", IsWheelStraight),
        DECLARE_NAPI_FUNCTION("broadwayCount", BroadwayCount),
        DECLARE_NAPI_FUNCTION("faceCardCount", FaceCardCount),
        DECLARE_NAPI_FUNCTION("isSuitedConnectors", IsSuitedConnectors),
        DECLARE_NAPI_FUNCTION("isPocketPair", IsPocketPair),
        DECLARE_NAPI_FUNCTION("holeCardsCategory", HoleCardsCategory),
        DECLARE_NAPI_FUNCTION("countSuitCards", CountSuitCards),
        DECLARE_NAPI_FUNCTION("countCardsAboveRank", CountCardsAboveRank),
        DECLARE_NAPI_FUNCTION("countCardsBelowRank", CountCardsBelowRank),
        DECLARE_NAPI_FUNCTION("blackjackValue", BlackjackValue),
        DECLARE_NAPI_FUNCTION("isBlackjack", IsBlackjack),
    };
    return napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
}
