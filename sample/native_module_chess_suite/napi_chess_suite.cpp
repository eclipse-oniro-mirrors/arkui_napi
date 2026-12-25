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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "chess_suite_common.h"
#include "napi/native_node_api.h"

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
    if (length > CHESS_MAX_TEXT_LENGTH) {
        napi_throw_error(env, nullptr, "Argument is too long");
        return false;
    }

    std::string buffer(length + CHESS_STRING_NUL_SIZE, '\0');
    size_t copied = 0;
    NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, &buffer[0], buffer.size(), &copied), false);
    result.assign(buffer, 0, copied);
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

    double number = 0.0;
    NAPI_CALL_BASE(env, napi_get_value_double(env, value, &number), false);
    if (!std::isfinite(number) || std::floor(number) != number) {
        napi_throw_error(env, nullptr, "Argument must be a finite integer");
        return false;
    }
    if (number < static_cast<double>(CHESS_MIN_INT_ARG) || number > static_cast<double>(CHESS_MAX_INT_ARG)) {
        napi_throw_error(env, nullptr, "Argument is out of the supported integer range");
        return false;
    }

    result = static_cast<int32_t>(number);
    return true;
}

bool ParseSquare(const std::string& square, int32_t& file, int32_t& rank)
{
    if (square.size() != static_cast<size_t>(CHESS_SQUARE_LENGTH)) {
        return false;
    }
    if (square[CHESS_SQUARE_FILE_POSITION] < CHESS_FILE_MIN || square[CHESS_SQUARE_FILE_POSITION] > CHESS_FILE_MAX) {
        return false;
    }
    if (square[CHESS_SQUARE_RANK_POSITION] < CHESS_RANK_MIN || square[CHESS_SQUARE_RANK_POSITION] > CHESS_RANK_MAX) {
        return false;
    }

    file = static_cast<int32_t>(square[CHESS_SQUARE_FILE_POSITION] - CHESS_FILE_MIN);
    rank = static_cast<int32_t>(square[CHESS_SQUARE_RANK_POSITION] - CHESS_RANK_MIN);
    return true;
}

std::string BuildSquare(int32_t file, int32_t rank)
{
    std::string square(CHESS_SQUARE_LENGTH, ' ');
    square[CHESS_SQUARE_FILE_POSITION] = static_cast<char>(file + CHESS_FILE_MIN);
    square[CHESS_SQUARE_RANK_POSITION] = static_cast<char>(rank + CHESS_RANK_MIN);
    return square;
}

bool ExtractSquareArg(napi_env env, napi_value value, std::string& result)
{
    std::string text;
    if (!ExtractStringArg(env, value, text)) {
        return false;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    if (!ParseSquare(text, file, rank)) {
        napi_throw_error(env, nullptr, "Square must be a file letter a-h and a rank digit 1-8");
        return false;
    }

    result = BuildSquare(file, rank);
    return true;
}

bool ExtractStringArrayArg(napi_env env, napi_value value, std::vector<std::string>& result)
{
    bool isArray = false;
    NAPI_CALL_BASE(env, napi_is_array(env, value, &isArray), false);
    if (!isArray) {
        napi_throw_error(env, nullptr, "Argument must be an array");
        return false;
    }

    uint32_t length = 0;
    NAPI_CALL_BASE(env, napi_get_array_length(env, value, &length), false);
    if (length > CHESS_MAX_LIST_LENGTH) {
        napi_throw_error(env, nullptr, "Array exceeds maximum length");
        return false;
    }

    result.clear();
    result.reserve(length);
    for (uint32_t i = CHESS_UINT32_INDEX_ZERO; i < length; ++i) {
        napi_value element = nullptr;
        NAPI_CALL_BASE(env, napi_get_element(env, value, i, &element), false);
        std::string text;
        if (!ExtractStringArg(env, element, text)) {
            return false;
        }
        result.push_back(text);
    }
    return true;
}

napi_value CreateStringValue(napi_env env, const std::string& value)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_string_utf8(env, value.c_str(), value.size(), &result));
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
        napi_value element = CreateStringValue(env, values[i]);
        NAPI_CALL(env, napi_set_element(env, result, static_cast<uint32_t>(i), element));
    }
    return result;
}

// Slides from a square in one direction, collecting every square until the board edge.
static void CollectSlide(int32_t file, int32_t rank, int32_t fileStep, int32_t rankStep,
                         std::vector<std::string>& out)
{
    int32_t nextFile = file + fileStep;
    int32_t nextRank = rank + rankStep;
    while (nextFile >= CHESS_MIN_FILE_INDEX && nextFile <= CHESS_MAX_FILE_INDEX &&
           nextRank >= CHESS_MIN_RANK_INDEX && nextRank <= CHESS_MAX_RANK_INDEX) {
        out.push_back(BuildSquare(nextFile, nextRank));
        nextFile += fileStep;
        nextRank += rankStep;
    }
}

// Collects every rook destination on an empty board.
static void CollectStraightMoves(int32_t file, int32_t rank, std::vector<std::string>& squares)
{
    for (int i = 0; i < CHESS_DIRECTION_COUNT; ++i) {
        CollectSlide(file, rank, CHESS_ROOK_FILE_STEPS[i], CHESS_ROOK_RANK_STEPS[i], squares);
    }
}

// Collects every bishop destination on an empty board.
static void CollectDiagonalMoves(int32_t file, int32_t rank, std::vector<std::string>& squares)
{
    for (int i = 0; i < CHESS_DIRECTION_COUNT; ++i) {
        CollectSlide(file, rank, CHESS_BISHOP_FILE_STEPS[i], CHESS_BISHOP_RANK_STEPS[i], squares);
    }
}

// Unit step from one coordinate toward another; zero when both are equal.
static int32_t StepToward(int32_t from, int32_t to)
{
    if (from == to) {
        return CHESS_OFFSET_ZERO;
    }
    if (from < to) {
        return CHESS_AXIS_STEP;
    }
    return -CHESS_AXIS_STEP;
}

napi_value SquareToIndex(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    return CreateInt32Value(env, file + CHESS_BOARD_WIDTH * rank);
}

napi_value IndexToSquare(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: index");

    int32_t index = CHESS_OFFSET_ZERO;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], index)) {
        return nullptr;
    }
    NAPI_ASSERT(env, index >= 0 && index <= CHESS_MAX_INDEX, "Index must be between 0 and 63");

    int32_t file = index % CHESS_BOARD_WIDTH;
    int32_t rank = index / CHESS_BOARD_WIDTH;
    return CreateStringValue(env, BuildSquare(file, rank));
}

napi_value IsValidSquare(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string text;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], text)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    return CreateBoolValue(env, ParseSquare(text, file, rank));
}

napi_value SquareColor(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    if ((file + rank) % CHESS_PARITY_DIVISOR == CHESS_PARITY_EVEN) {
        return CreateStringValue(env, CHESS_SQUARE_DARK_TEXT);
    }
    return CreateStringValue(env, CHESS_SQUARE_LIGHT_TEXT);
}

napi_value FileIndexOfSquare(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    return CreateInt32Value(env, file);
}

napi_value RankIndexOfSquare(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    return CreateInt32Value(env, rank);
}

napi_value SquareFromIndices(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: file, rank");

    int32_t file = CHESS_OFFSET_ZERO;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], file)) {
        return nullptr;
    }
    NAPI_ASSERT(env, file >= CHESS_MIN_FILE_INDEX && file <= CHESS_MAX_FILE_INDEX, "File index must be 0 to 7");

    int32_t rank = CHESS_OFFSET_ZERO;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ONE], rank)) {
        return nullptr;
    }
    NAPI_ASSERT(env, rank >= CHESS_MIN_RANK_INDEX && rank <= CHESS_MAX_RANK_INDEX, "Rank index must be 0 to 7");

    return CreateStringValue(env, BuildSquare(file, rank));
}

napi_value KnightMoveCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    int32_t count = CHESS_OFFSET_ZERO;
    for (int i = 0; i < CHESS_KNIGHT_MOVE_COUNT; ++i) {
        int32_t nextFile = file + CHESS_KNIGHT_FILE_OFFSETS[i];
        int32_t nextRank = rank + CHESS_KNIGHT_RANK_OFFSETS[i];
        if (nextFile >= CHESS_MIN_FILE_INDEX && nextFile <= CHESS_MAX_FILE_INDEX && nextRank >= CHESS_MIN_RANK_INDEX &&
            nextRank <= CHESS_MAX_RANK_INDEX) {
            ++count;
        }
    }
    return CreateInt32Value(env, count);
}

napi_value KnightMoveSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    for (int i = 0; i < CHESS_KNIGHT_MOVE_COUNT; ++i) {
        int32_t nextFile = file + CHESS_KNIGHT_FILE_OFFSETS[i];
        int32_t nextRank = rank + CHESS_KNIGHT_RANK_OFFSETS[i];
        if (nextFile >= CHESS_MIN_FILE_INDEX && nextFile <= CHESS_MAX_FILE_INDEX && nextRank >= CHESS_MIN_RANK_INDEX &&
            nextRank <= CHESS_MAX_RANK_INDEX) {
            squares.push_back(BuildSquare(nextFile, nextRank));
        }
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value BishopMoveCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    CollectDiagonalMoves(file, rank, squares);
    return CreateInt32Value(env, static_cast<int32_t>(squares.size()));
}

napi_value BishopMoveSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    CollectDiagonalMoves(file, rank, squares);
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value RookMoveCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    CollectStraightMoves(file, rank, squares);
    return CreateInt32Value(env, static_cast<int32_t>(squares.size()));
}

napi_value RookMoveSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    CollectStraightMoves(file, rank, squares);
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value QueenMoveCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    CollectStraightMoves(file, rank, squares);
    CollectDiagonalMoves(file, rank, squares);
    return CreateInt32Value(env, static_cast<int32_t>(squares.size()));
}

napi_value QueenMoveSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    CollectStraightMoves(file, rank, squares);
    CollectDiagonalMoves(file, rank, squares);
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value KingMoveCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    int32_t count = CHESS_OFFSET_ZERO;
    for (int i = 0; i < CHESS_KING_MOVE_COUNT; ++i) {
        int32_t nextFile = file + CHESS_KING_FILE_OFFSETS[i];
        int32_t nextRank = rank + CHESS_KING_RANK_OFFSETS[i];
        if (nextFile >= CHESS_MIN_FILE_INDEX && nextFile <= CHESS_MAX_FILE_INDEX && nextRank >= CHESS_MIN_RANK_INDEX &&
            nextRank <= CHESS_MAX_RANK_INDEX) {
            ++count;
        }
    }
    return CreateInt32Value(env, count);
}

napi_value KingMoveSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    std::vector<std::string> squares;
    for (int i = 0; i < CHESS_KING_MOVE_COUNT; ++i) {
        int32_t nextFile = file + CHESS_KING_FILE_OFFSETS[i];
        int32_t nextRank = rank + CHESS_KING_RANK_OFFSETS[i];
        if (nextFile >= CHESS_MIN_FILE_INDEX && nextFile <= CHESS_MAX_FILE_INDEX && nextRank >= CHESS_MIN_RANK_INDEX &&
            nextRank <= CHESS_MAX_RANK_INDEX) {
            squares.push_back(BuildSquare(nextFile, nextRank));
        }
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value IsSameFile(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: first, second");

    std::string first;
    std::string second;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], first)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], second)) {
        return nullptr;
    }

    return CreateBoolValue(env, first[CHESS_SQUARE_FILE_POSITION] == second[CHESS_SQUARE_FILE_POSITION]);
}

napi_value IsSameRank(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: first, second");

    std::string first;
    std::string second;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], first)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], second)) {
        return nullptr;
    }

    return CreateBoolValue(env, first[CHESS_SQUARE_RANK_POSITION] == second[CHESS_SQUARE_RANK_POSITION]);
}

napi_value IsSameDiagonal(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: first, second");

    std::string first;
    std::string second;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], first)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], second)) {
        return nullptr;
    }

    int32_t firstFile = CHESS_OFFSET_ZERO;
    int32_t firstRank = CHESS_OFFSET_ZERO;
    int32_t secondFile = CHESS_OFFSET_ZERO;
    int32_t secondRank = CHESS_OFFSET_ZERO;
    ParseSquare(first, firstFile, firstRank);
    ParseSquare(second, secondFile, secondRank);
    int32_t fileDelta = firstFile - secondFile;
    int32_t rankDelta = firstRank - secondRank;
    if (fileDelta < CHESS_OFFSET_ZERO) {
        fileDelta = -fileDelta;
    }
    if (rankDelta < CHESS_OFFSET_ZERO) {
        rankDelta = -rankDelta;
    }
    return CreateBoolValue(env, fileDelta == rankDelta);
}

napi_value MirrorFile(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    return CreateStringValue(env, BuildSquare(CHESS_MAX_FILE_INDEX - file, rank));
}

napi_value MirrorRank(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: square");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    return CreateStringValue(env, BuildSquare(file, CHESS_MAX_RANK_INDEX - rank));
}

napi_value SquareDistance(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: first, second");

    std::string first;
    std::string second;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], first)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], second)) {
        return nullptr;
    }

    int32_t firstFile = CHESS_OFFSET_ZERO;
    int32_t firstRank = CHESS_OFFSET_ZERO;
    int32_t secondFile = CHESS_OFFSET_ZERO;
    int32_t secondRank = CHESS_OFFSET_ZERO;
    ParseSquare(first, firstFile, firstRank);
    ParseSquare(second, secondFile, secondRank);
    int32_t fileDelta = firstFile - secondFile;
    int32_t rankDelta = firstRank - secondRank;
    if (fileDelta < CHESS_OFFSET_ZERO) {
        fileDelta = -fileDelta;
    }
    if (rankDelta < CHESS_OFFSET_ZERO) {
        rankDelta = -rankDelta;
    }
    int32_t distance = fileDelta;
    if (rankDelta > distance) {
        distance = rankDelta;
    }
    return CreateInt32Value(env, distance);
}

napi_value SquaresBetween(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: first, second");

    std::string first;
    std::string second;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], first)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], second)) {
        return nullptr;
    }

    int32_t firstFile = CHESS_OFFSET_ZERO;
    int32_t firstRank = CHESS_OFFSET_ZERO;
    int32_t secondFile = CHESS_OFFSET_ZERO;
    int32_t secondRank = CHESS_OFFSET_ZERO;
    ParseSquare(first, firstFile, firstRank);
    ParseSquare(second, secondFile, secondRank);
    int32_t fileDelta = firstFile - secondFile;
    int32_t rankDelta = firstRank - secondRank;
    if (fileDelta < CHESS_OFFSET_ZERO) {
        fileDelta = -fileDelta;
    }
    if (rankDelta < CHESS_OFFSET_ZERO) {
        rankDelta = -rankDelta;
    }
    bool aligned = fileDelta == CHESS_OFFSET_ZERO || rankDelta == CHESS_OFFSET_ZERO || fileDelta == rankDelta;
    NAPI_ASSERT(env, aligned, "Squares must share a file, a rank or a diagonal");

    std::vector<std::string> squares;
    int32_t fileStep = StepToward(firstFile, secondFile);
    int32_t rankStep = StepToward(firstRank, secondRank);
    int32_t walkFile = firstFile + fileStep;
    int32_t walkRank = firstRank + rankStep;
    while (walkFile != secondFile || walkRank != secondRank) {
        squares.push_back(BuildSquare(walkFile, walkRank));
        walkFile += fileStep;
        walkRank += rankStep;
    }
    return CreateStringArrayValue(env, squares);
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("squareToIndex", SquareToIndex),
        DECLARE_NAPI_FUNCTION("indexToSquare", IndexToSquare),
        DECLARE_NAPI_FUNCTION("isValidSquare", IsValidSquare),
        DECLARE_NAPI_FUNCTION("squareColor", SquareColor),
        DECLARE_NAPI_FUNCTION("fileIndex", FileIndexOfSquare),
        DECLARE_NAPI_FUNCTION("rankIndex", RankIndexOfSquare),
        DECLARE_NAPI_FUNCTION("squareFromIndices", SquareFromIndices),
        DECLARE_NAPI_FUNCTION("knightMoveCount", KnightMoveCount),
        DECLARE_NAPI_FUNCTION("knightMoveSquares", KnightMoveSquares),
        DECLARE_NAPI_FUNCTION("bishopMoveCount", BishopMoveCount),
        DECLARE_NAPI_FUNCTION("bishopMoveSquares", BishopMoveSquares),
        DECLARE_NAPI_FUNCTION("rookMoveCount", RookMoveCount),
        DECLARE_NAPI_FUNCTION("rookMoveSquares", RookMoveSquares),
        DECLARE_NAPI_FUNCTION("queenMoveCount", QueenMoveCount),
        DECLARE_NAPI_FUNCTION("queenMoveSquares", QueenMoveSquares),
        DECLARE_NAPI_FUNCTION("kingMoveCount", KingMoveCount),
        DECLARE_NAPI_FUNCTION("kingMoveSquares", KingMoveSquares),
        DECLARE_NAPI_FUNCTION("isSameFile", IsSameFile),
        DECLARE_NAPI_FUNCTION("isSameRank", IsSameRank),
        DECLARE_NAPI_FUNCTION("isSameDiagonal", IsSameDiagonal),
        DECLARE_NAPI_FUNCTION("mirrorFile", MirrorFile),
        DECLARE_NAPI_FUNCTION("mirrorRank", MirrorRank),
        DECLARE_NAPI_FUNCTION("squareDistance", SquareDistance),
        DECLARE_NAPI_FUNCTION("squaresBetween", SquaresBetween),
    };
    NAPI_CALL(env, napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc));
    NAPI_CALL_BASE(env, RegisterChessOpsFunctions(env, exports), nullptr);
    return exports;
}
EXTERN_C_END

static napi_module chessSuiteModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "chessSuite",
    .nm_priv = ((void*)0),
    .reserved = { 0 },
};

extern "C" __attribute__((constructor)) void ChessSuiteRegisterModule(void)
{
    napi_module_register(&chessSuiteModule);
}
