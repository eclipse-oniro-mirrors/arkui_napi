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

#ifndef SAMPLE_NATIVE_MODULE_CHESS_SUITE_COMMON_H
#define SAMPLE_NATIVE_MODULE_CHESS_SUITE_COMMON_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_api.h"

constexpr int REQUIRED_ARGS_ONE = 1;
constexpr int REQUIRED_ARGS_TWO = 2;
constexpr int ARG_INDEX_ZERO = 0;
constexpr int ARG_INDEX_ONE = 1;

constexpr int CHESS_BOARD_WIDTH = 8;
constexpr int CHESS_SQUARE_COUNT = 64;
constexpr int CHESS_MAX_INDEX = CHESS_SQUARE_COUNT - 1;
constexpr int CHESS_MIN_FILE_INDEX = 0;
constexpr int CHESS_MAX_FILE_INDEX = CHESS_BOARD_WIDTH - 1;
constexpr int CHESS_MIN_RANK_INDEX = 0;
constexpr int CHESS_MAX_RANK_INDEX = CHESS_BOARD_WIDTH - 1;

constexpr char CHESS_FILE_MIN = 'a';
constexpr char CHESS_FILE_MAX = 'h';
constexpr char CHESS_RANK_MIN = '1';
constexpr char CHESS_RANK_MAX = '8';
constexpr int CHESS_SQUARE_LENGTH = 2;
constexpr int CHESS_SQUARE_FILE_POSITION = 0;
constexpr int CHESS_SQUARE_RANK_POSITION = 1;
constexpr size_t CHESS_SINGLE_CHAR_LENGTH = 1;

constexpr int CHESS_OFFSET_ZERO = 0;
constexpr int CHESS_AXIS_STEP = 1;
constexpr int CHESS_INDEX_OFFSET = 1;
constexpr int CHESS_PARITY_EVEN = 0;
constexpr int CHESS_PARITY_DIVISOR = 2;

constexpr int CHESS_KNIGHT_NEAR_STEP = 1;
constexpr int CHESS_KNIGHT_FAR_STEP = 2;
constexpr int CHESS_KNIGHT_MOVE_COUNT = 8;
constexpr int CHESS_KING_MOVE_COUNT = 8;
constexpr int CHESS_DIRECTION_COUNT = 4;

const int CHESS_KNIGHT_FILE_OFFSETS[CHESS_KNIGHT_MOVE_COUNT] = {
    -CHESS_KNIGHT_FAR_STEP, -CHESS_KNIGHT_FAR_STEP, -CHESS_KNIGHT_NEAR_STEP, -CHESS_KNIGHT_NEAR_STEP,
    CHESS_KNIGHT_NEAR_STEP, CHESS_KNIGHT_NEAR_STEP, CHESS_KNIGHT_FAR_STEP,   CHESS_KNIGHT_FAR_STEP,
};
const int CHESS_KNIGHT_RANK_OFFSETS[CHESS_KNIGHT_MOVE_COUNT] = {
    -CHESS_KNIGHT_NEAR_STEP, CHESS_KNIGHT_NEAR_STEP, -CHESS_KNIGHT_FAR_STEP,  CHESS_KNIGHT_FAR_STEP,
    -CHESS_KNIGHT_FAR_STEP,  CHESS_KNIGHT_FAR_STEP,  -CHESS_KNIGHT_NEAR_STEP, CHESS_KNIGHT_NEAR_STEP,
};
const int CHESS_KING_FILE_OFFSETS[CHESS_KING_MOVE_COUNT] = {
    -CHESS_AXIS_STEP,  -CHESS_AXIS_STEP, -CHESS_AXIS_STEP, CHESS_OFFSET_ZERO,
    CHESS_OFFSET_ZERO, CHESS_AXIS_STEP,  CHESS_AXIS_STEP,  CHESS_AXIS_STEP,
};
const int CHESS_KING_RANK_OFFSETS[CHESS_KING_MOVE_COUNT] = {
    -CHESS_AXIS_STEP, CHESS_OFFSET_ZERO, CHESS_AXIS_STEP,   -CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,  -CHESS_AXIS_STEP,  CHESS_OFFSET_ZERO, CHESS_AXIS_STEP,
};
const int CHESS_ROOK_FILE_STEPS[CHESS_DIRECTION_COUNT] = {
    -CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,
    CHESS_OFFSET_ZERO,
    CHESS_OFFSET_ZERO,
};
const int CHESS_ROOK_RANK_STEPS[CHESS_DIRECTION_COUNT] = {
    CHESS_OFFSET_ZERO,
    CHESS_OFFSET_ZERO,
    -CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,
};
const int CHESS_BISHOP_FILE_STEPS[CHESS_DIRECTION_COUNT] = {
    -CHESS_AXIS_STEP,
    -CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,
};
const int CHESS_BISHOP_RANK_STEPS[CHESS_DIRECTION_COUNT] = {
    -CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,
    -CHESS_AXIS_STEP,
    CHESS_AXIS_STEP,
};

constexpr int CHESS_COLOR_WHITE = 0;
constexpr int CHESS_COLOR_BLACK = 1;
const char* const CHESS_COLOR_WHITE_TEXT = "white";
const char* const CHESS_COLOR_BLACK_TEXT = "black";
const char* const CHESS_SQUARE_LIGHT_TEXT = "light";
const char* const CHESS_SQUARE_DARK_TEXT = "dark";

constexpr int CHESS_PAWN_WHITE_DIRECTION = 1;
constexpr int CHESS_PAWN_BLACK_DIRECTION = -1;
constexpr int CHESS_PAWN_WHITE_START_RANK = 1;
constexpr int CHESS_PAWN_BLACK_START_RANK = 6;
constexpr int CHESS_PAWN_DOUBLE_STEP = 2;
constexpr int CHESS_EDGE_EXIT_STEPS = 1;

constexpr size_t CHESS_MAX_LIST_LENGTH = 1024;
constexpr size_t CHESS_MAX_TEXT_LENGTH = 256;
constexpr size_t CHESS_STRING_NUL_SIZE = 1;
constexpr int CHESS_MIN_INT_ARG = 0;
constexpr int CHESS_MAX_INT_ARG = 1024;
constexpr uint32_t CHESS_UINT32_INDEX_ZERO = 0;

constexpr char CHESS_FEN_ROW_SEPARATOR = '/';
constexpr int CHESS_FEN_ROW_COUNT = 8;
constexpr int CHESS_FEN_ROW_WIDTH = 8;
const char* const CHESS_FEN_PIECE_CHARS = "pnbrqkPNBRQK";
constexpr int CHESS_FEN_PIECE_CHAR_COUNT = 12;
constexpr char CHESS_FEN_DIGIT_MIN = '1';
constexpr char CHESS_FEN_DIGIT_MAX = '8';
constexpr char CHESS_DIGIT_ZERO = '0';
constexpr char CHESS_EMPTY_SQUARE_CHAR = '.';
constexpr char CHESS_BOARD_OCCUPIED_CHAR = 'x';
constexpr int CHESS_FEN_SEPARATOR_SPAN = 1;
const char* const CHESS_RANGE_SEPARATOR_TEXT = ":";

bool ExtractStringArg(napi_env env, napi_value value, std::string& result);
bool ExtractInt32Arg(napi_env env, napi_value value, int32_t& result);
bool ExtractSquareArg(napi_env env, napi_value value, std::string& result);
bool ExtractStringArrayArg(napi_env env, napi_value value, std::vector<std::string>& result);
napi_value CreateStringValue(napi_env env, const std::string& value);
napi_value CreateInt32Value(napi_env env, int32_t value);
napi_value CreateBoolValue(napi_env env, bool value);
napi_value CreateStringArrayValue(napi_env env, const std::vector<std::string>& values);
bool ParseSquare(const std::string& square, int32_t& file, int32_t& rank);
std::string BuildSquare(int32_t file, int32_t rank);

napi_value SquareToIndex(napi_env env, napi_callback_info info);
napi_value IndexToSquare(napi_env env, napi_callback_info info);
napi_value IsValidSquare(napi_env env, napi_callback_info info);
napi_value SquareColor(napi_env env, napi_callback_info info);
napi_value FileIndexOfSquare(napi_env env, napi_callback_info info);
napi_value RankIndexOfSquare(napi_env env, napi_callback_info info);
napi_value SquareFromIndices(napi_env env, napi_callback_info info);
napi_value KnightMoveCount(napi_env env, napi_callback_info info);
napi_value KnightMoveSquares(napi_env env, napi_callback_info info);
napi_value BishopMoveCount(napi_env env, napi_callback_info info);
napi_value BishopMoveSquares(napi_env env, napi_callback_info info);
napi_value RookMoveCount(napi_env env, napi_callback_info info);
napi_value RookMoveSquares(napi_env env, napi_callback_info info);
napi_value QueenMoveCount(napi_env env, napi_callback_info info);
napi_value QueenMoveSquares(napi_env env, napi_callback_info info);
napi_value KingMoveCount(napi_env env, napi_callback_info info);
napi_value KingMoveSquares(napi_env env, napi_callback_info info);
napi_value IsSameFile(napi_env env, napi_callback_info info);
napi_value IsSameRank(napi_env env, napi_callback_info info);
napi_value IsSameDiagonal(napi_env env, napi_callback_info info);
napi_value MirrorFile(napi_env env, napi_callback_info info);
napi_value MirrorRank(napi_env env, napi_callback_info info);
napi_value SquareDistance(napi_env env, napi_callback_info info);
napi_value SquaresBetween(napi_env env, napi_callback_info info);

napi_value PawnAttackSquares(napi_env env, napi_callback_info info);
napi_value PawnPushSquares(napi_env env, napi_callback_info info);
napi_value FileSquares(napi_env env, napi_callback_info info);
napi_value RankSquares(napi_env env, napi_callback_info info);
napi_value DiagonalSquares(napi_env env, napi_callback_info info);
napi_value EdgeDistance(napi_env env, napi_callback_info info);
napi_value KnightAttacks(napi_env env, napi_callback_info info);
napi_value KingAttacks(napi_env env, napi_callback_info info);
napi_value LineSquares(napi_env env, napi_callback_info info);
napi_value RangeSquareCount(napi_env env, napi_callback_info info);
napi_value FenPieceSquares(napi_env env, napi_callback_info info);
napi_value FenPieceCount(napi_env env, napi_callback_info info);
napi_value FenOccupiedCount(napi_env env, napi_callback_info info);
napi_value FenRowStrings(napi_env env, napi_callback_info info);
napi_value FenIsValid(napi_env env, napi_callback_info info);
napi_value FenEmptySquares(napi_env env, napi_callback_info info);
napi_value FenCharAt(napi_env env, napi_callback_info info);
napi_value BoardRowsOccupied(napi_env env, napi_callback_info info);
napi_value BoardRowCount(napi_env env, napi_callback_info info);
napi_value BoardRowsFull(napi_env env, napi_callback_info info);
napi_value BoardRowsEmpty(napi_env env, napi_callback_info info);
napi_value BoundingRangeOfSquares(napi_env env, napi_callback_info info);

napi_status RegisterChessOpsFunctions(napi_env env, napi_value exports);

#endif // SAMPLE_NATIVE_MODULE_CHESS_SUITE_COMMON_H
