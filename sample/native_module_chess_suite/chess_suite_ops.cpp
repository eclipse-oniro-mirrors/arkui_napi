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

#include "chess_suite_common.h"
#include "napi/native_node_api.h"

// Extracts a piece color string, white or black, as a direction selector.
static bool ExtractColorArg(napi_env env, napi_value value, int32_t& result)
{
    std::string text;
    if (!ExtractStringArg(env, value, text)) {
        return false;
    }
    if (text == CHESS_COLOR_WHITE_TEXT) {
        result = CHESS_COLOR_WHITE;
        return true;
    }
    if (text == CHESS_COLOR_BLACK_TEXT) {
        result = CHESS_COLOR_BLACK;
        return true;
    }
    napi_throw_error(env, nullptr, "Color must be white or black");
    return false;
}

// Returns true when the character is one of the twelve FEN piece letters.
static bool IsFenPieceChar(char symbol)
{
    for (int i = 0; i < CHESS_FEN_PIECE_CHAR_COUNT; ++i) {
        if (CHESS_FEN_PIECE_CHARS[i] == symbol) {
            return true;
        }
    }
    return false;
}

// Expands one FEN row to board width; digits become runs of empty squares.
static bool ExpandFenRow(const std::string& row, std::string& expanded)
{
    expanded.clear();
    for (size_t i = 0; i < row.size(); ++i) {
        char symbol = row[i];
        if (IsFenPieceChar(symbol)) {
            expanded.push_back(symbol);
            continue;
        }
        if (symbol >= CHESS_FEN_DIGIT_MIN && symbol <= CHESS_FEN_DIGIT_MAX) {
            int32_t emptyCount = static_cast<int32_t>(symbol - CHESS_DIGIT_ZERO);
            expanded.append(static_cast<size_t>(emptyCount), CHESS_EMPTY_SQUARE_CHAR);
            continue;
        }
        return false;
    }
    return expanded.size() == static_cast<size_t>(CHESS_FEN_ROW_WIDTH);
}

// Validates a FEN placement field and expands every row to board width; row 0 is rank 8.
static bool TryExpandFenPlacement(const std::string& fen, std::vector<std::string>& rows)
{
    rows.clear();
    size_t start = 0;
    for (size_t i = 0; i < fen.size(); ++i) {
        if (fen[i] != CHESS_FEN_ROW_SEPARATOR) {
            continue;
        }
        std::string row;
        if (!ExpandFenRow(fen.substr(start, i - start), row)) {
            return false;
        }
        rows.push_back(row);
        start = i + static_cast<size_t>(CHESS_FEN_SEPARATOR_SPAN);
    }

    std::string lastRow;
    if (!ExpandFenRow(fen.substr(start), lastRow)) {
        return false;
    }
    rows.push_back(lastRow);
    return rows.size() == static_cast<size_t>(CHESS_FEN_ROW_COUNT);
}

// Extracts and validates a FEN placement argument, expanding every row.
static bool ExtractFenPlacementArg(napi_env env, napi_value value, std::vector<std::string>& rows)
{
    std::string fen;
    if (!ExtractStringArg(env, value, fen)) {
        return false;
    }
    if (!TryExpandFenPlacement(fen, rows)) {
        napi_throw_error(env, nullptr, "FEN placement must hold 8 ranks of 8 squares");
        return false;
    }
    return true;
}

// Validates that rows holds 8 strings of 8 occupied or empty characters.
static bool TryParseBoardRows(const std::vector<std::string>& rows)
{
    if (rows.size() != static_cast<size_t>(CHESS_FEN_ROW_COUNT)) {
        return false;
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].size() != static_cast<size_t>(CHESS_FEN_ROW_WIDTH)) {
            return false;
        }
        for (size_t j = 0; j < rows[i].size(); ++j) {
            char symbol = rows[i][j];
            if (symbol != CHESS_BOARD_OCCUPIED_CHAR && symbol != CHESS_EMPTY_SQUARE_CHAR) {
                return false;
            }
        }
    }
    return true;
}

// Extracts a board row list: 8 strings of 8 'x' or '.' characters.
static bool ExtractBoardRowsArg(napi_env env, napi_value value, std::vector<std::string>& rows)
{
    if (!ExtractStringArrayArg(env, value, rows)) {
        return false;
    }
    if (!TryParseBoardRows(rows)) {
        napi_throw_error(env, nullptr, "Board rows must hold 8 strings of 8 x or dot characters");
        return false;
    }
    return true;
}

napi_value PawnAttackSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: square, color");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t color = CHESS_COLOR_WHITE;
    if (!ExtractColorArg(env, argv[ARG_INDEX_ONE], color)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    int32_t direction = CHESS_PAWN_BLACK_DIRECTION;
    if (color == CHESS_COLOR_WHITE) {
        direction = CHESS_PAWN_WHITE_DIRECTION;
    }

    std::vector<std::string> squares;
    int32_t attackRank = rank + direction;
    for (int i = 0; i < CHESS_DIRECTION_COUNT; ++i) {
        int32_t sideStep = CHESS_ROOK_FILE_STEPS[i];
        if (sideStep == CHESS_OFFSET_ZERO) {
            continue;
        }
        int32_t attackFile = file + sideStep;
        if (attackFile >= CHESS_MIN_FILE_INDEX && attackFile <= CHESS_MAX_FILE_INDEX && attackRank >=
            CHESS_MIN_RANK_INDEX && attackRank <= CHESS_MAX_RANK_INDEX) {
            squares.push_back(BuildSquare(attackFile, attackRank));
        }
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value PawnPushSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: square, color");

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], square)) {
        return nullptr;
    }

    int32_t color = CHESS_COLOR_WHITE;
    if (!ExtractColorArg(env, argv[ARG_INDEX_ONE], color)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    int32_t direction = CHESS_PAWN_BLACK_DIRECTION;
    int32_t startRank = CHESS_PAWN_BLACK_START_RANK;
    if (color == CHESS_COLOR_WHITE) {
        direction = CHESS_PAWN_WHITE_DIRECTION;
        startRank = CHESS_PAWN_WHITE_START_RANK;
    }
    NAPI_ASSERT(env, rank != startRank - direction, "Pawns never stand behind their start rank");

    std::vector<std::string> squares;
    squares.push_back(BuildSquare(file, rank + direction));
    if (rank == startRank) {
        squares.push_back(BuildSquare(file, rank + CHESS_PAWN_DOUBLE_STEP * direction));
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value FileSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: file letter");

    std::string text;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], text)) {
        return nullptr;
    }
    NAPI_ASSERT(env,
                text.size() == CHESS_SINGLE_CHAR_LENGTH && text[CHESS_SQUARE_FILE_POSITION] >= CHESS_FILE_MIN &&
                    text[CHESS_SQUARE_FILE_POSITION] <= CHESS_FILE_MAX,
                "File must be a single letter a-h");

    std::vector<std::string> squares;
    for (int rank = CHESS_MIN_RANK_INDEX; rank <= CHESS_MAX_RANK_INDEX; ++rank) {
        squares.push_back(BuildSquare(text[CHESS_SQUARE_FILE_POSITION] - CHESS_FILE_MIN, rank));
    }
    return CreateStringArrayValue(env, squares);
}

napi_value RankSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: rank digit");

    std::string text;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], text)) {
        return nullptr;
    }
    NAPI_ASSERT(env,
                text.size() == CHESS_SINGLE_CHAR_LENGTH && text[CHESS_SQUARE_RANK_POSITION] >= CHESS_RANK_MIN &&
                    text[CHESS_SQUARE_RANK_POSITION] <= CHESS_RANK_MAX,
                "Rank must be a single digit 1-8");

    std::vector<std::string> squares;
    for (int file = CHESS_MIN_FILE_INDEX; file <= CHESS_MAX_FILE_INDEX; ++file) {
        squares.push_back(BuildSquare(file, text[CHESS_SQUARE_RANK_POSITION] - CHESS_RANK_MIN));
    }
    return CreateStringArrayValue(env, squares);
}

napi_value DiagonalSquares(napi_env env, napi_callback_info info)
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
    squares.push_back(square);
    for (int i = 0; i < CHESS_DIRECTION_COUNT; ++i) {
        int32_t nextFile = file + CHESS_BISHOP_FILE_STEPS[i];
        int32_t nextRank = rank + CHESS_BISHOP_RANK_STEPS[i];
        while (nextFile >= CHESS_MIN_FILE_INDEX && nextFile <= CHESS_MAX_FILE_INDEX &&
               nextRank >= CHESS_MIN_RANK_INDEX && nextRank <= CHESS_MAX_RANK_INDEX) {
            squares.push_back(BuildSquare(nextFile, nextRank));
            nextFile += CHESS_BISHOP_FILE_STEPS[i];
            nextRank += CHESS_BISHOP_RANK_STEPS[i];
        }
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value EdgeDistance(napi_env env, napi_callback_info info)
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
    int32_t fileEdge = file;
    if (CHESS_MAX_FILE_INDEX - file < fileEdge) {
        fileEdge = CHESS_MAX_FILE_INDEX - file;
    }
    int32_t rankEdge = rank;
    if (CHESS_MAX_RANK_INDEX - rank < rankEdge) {
        rankEdge = CHESS_MAX_RANK_INDEX - rank;
    }
    int32_t edge = fileEdge;
    if (rankEdge < edge) {
        edge = rankEdge;
    }
    return CreateInt32Value(env, edge + CHESS_EDGE_EXIT_STEPS);
}

napi_value KnightAttacks(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: target, source");

    std::string target;
    std::string source;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], target)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], source)) {
        return nullptr;
    }

    int32_t targetFile = CHESS_OFFSET_ZERO;
    int32_t targetRank = CHESS_OFFSET_ZERO;
    int32_t sourceFile = CHESS_OFFSET_ZERO;
    int32_t sourceRank = CHESS_OFFSET_ZERO;
    ParseSquare(target, targetFile, targetRank);
    ParseSquare(source, sourceFile, sourceRank);
    for (int i = 0; i < CHESS_KNIGHT_MOVE_COUNT; ++i) {
        if (sourceFile + CHESS_KNIGHT_FILE_OFFSETS[i] == targetFile &&
            sourceRank + CHESS_KNIGHT_RANK_OFFSETS[i] == targetRank) {
            return CreateBoolValue(env, true);
        }
    }
    return CreateBoolValue(env, false);
}

napi_value KingAttacks(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: target, source");

    std::string target;
    std::string source;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ZERO], target)) {
        return nullptr;
    }
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], source)) {
        return nullptr;
    }

    int32_t targetFile = CHESS_OFFSET_ZERO;
    int32_t targetRank = CHESS_OFFSET_ZERO;
    int32_t sourceFile = CHESS_OFFSET_ZERO;
    int32_t sourceRank = CHESS_OFFSET_ZERO;
    ParseSquare(target, targetFile, targetRank);
    ParseSquare(source, sourceFile, sourceRank);
    int32_t fileDelta = targetFile - sourceFile;
    int32_t rankDelta = targetRank - sourceRank;
    if (fileDelta < CHESS_OFFSET_ZERO) {
        fileDelta = -fileDelta;
    }
    if (rankDelta < CHESS_OFFSET_ZERO) {
        rankDelta = -rankDelta;
    }
    return CreateBoolValue(env, fileDelta <= CHESS_AXIS_STEP && rankDelta <= CHESS_AXIS_STEP);
}

napi_value LineSquares(napi_env env, napi_callback_info info)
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
    squares.push_back(first);
    int32_t fileStep = firstFile < secondFile ? CHESS_AXIS_STEP : -CHESS_AXIS_STEP;
    int32_t rankStep = firstRank < secondRank ? CHESS_AXIS_STEP : -CHESS_AXIS_STEP;
    int32_t walkFile = firstFile + fileStep;
    int32_t walkRank = firstRank + rankStep;
    while (walkFile != secondFile || walkRank != secondRank) {
        squares.push_back(BuildSquare(walkFile, walkRank));
        walkFile += fileStep;
        walkRank += rankStep;
    }
    squares.push_back(second);
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value RangeSquareCount(napi_env env, napi_callback_info info)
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
    int32_t lowFile = firstFile;
    int32_t highFile = secondFile;
    if (lowFile > highFile) {
        lowFile = secondFile;
        highFile = firstFile;
    }
    int32_t lowRank = firstRank;
    int32_t highRank = secondRank;
    if (lowRank > highRank) {
        lowRank = secondRank;
        highRank = firstRank;
    }
    int32_t width = highFile - lowFile + CHESS_INDEX_OFFSET;
    int32_t height = highRank - lowRank + CHESS_INDEX_OFFSET;
    return CreateInt32Value(env, width * height);
}

napi_value FenPieceSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: fen, piece");

    std::vector<std::string> rows;
    if (!ExtractFenPlacementArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    std::string piece;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ONE], piece)) {
        return nullptr;
    }
    NAPI_ASSERT(env, piece.size() == CHESS_SINGLE_CHAR_LENGTH && IsFenPieceChar(piece[CHESS_SQUARE_FILE_POSITION]),
                "Piece must be one FEN piece letter");

    char wanted = piece[CHESS_SQUARE_FILE_POSITION];
    std::vector<std::string> squares;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] != wanted) {
                continue;
            }
            int32_t file = static_cast<int32_t>(col);
            int32_t rank = CHESS_MAX_RANK_INDEX - static_cast<int32_t>(row);
            squares.push_back(BuildSquare(file, rank));
        }
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value FenPieceCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: fen, piece");

    std::vector<std::string> rows;
    if (!ExtractFenPlacementArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    std::string piece;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ONE], piece)) {
        return nullptr;
    }
    NAPI_ASSERT(env, piece.size() == CHESS_SINGLE_CHAR_LENGTH && IsFenPieceChar(piece[CHESS_SQUARE_FILE_POSITION]),
                "Piece must be one FEN piece letter");

    char wanted = piece[CHESS_SQUARE_FILE_POSITION];
    int32_t count = CHESS_OFFSET_ZERO;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] == wanted) {
                ++count;
            }
        }
    }
    return CreateInt32Value(env, count);
}

napi_value FenOccupiedCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: fen");

    std::vector<std::string> rows;
    if (!ExtractFenPlacementArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    int32_t count = CHESS_OFFSET_ZERO;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] != CHESS_EMPTY_SQUARE_CHAR) {
                ++count;
            }
        }
    }
    return CreateInt32Value(env, count);
}

napi_value FenRowStrings(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: fen");

    std::vector<std::string> rows;
    if (!ExtractFenPlacementArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    return CreateStringArrayValue(env, rows);
}

napi_value FenIsValid(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: fen");

    std::string fen;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], fen)) {
        return nullptr;
    }

    std::vector<std::string> rows;
    return CreateBoolValue(env, TryExpandFenPlacement(fen, rows));
}

napi_value FenEmptySquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: fen");

    std::vector<std::string> rows;
    if (!ExtractFenPlacementArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    int32_t count = CHESS_OFFSET_ZERO;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] == CHESS_EMPTY_SQUARE_CHAR) {
                ++count;
            }
        }
    }
    return CreateInt32Value(env, count);
}

napi_value FenCharAt(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: fen, square");

    std::vector<std::string> rows;
    if (!ExtractFenPlacementArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    std::string square;
    if (!ExtractSquareArg(env, argv[ARG_INDEX_ONE], square)) {
        return nullptr;
    }

    int32_t file = CHESS_OFFSET_ZERO;
    int32_t rank = CHESS_OFFSET_ZERO;
    ParseSquare(square, file, rank);
    int32_t row = CHESS_MAX_RANK_INDEX - rank;
    char symbol = rows[static_cast<size_t>(row)][static_cast<size_t>(file)];
    return CreateStringValue(env, std::string(CHESS_SINGLE_CHAR_LENGTH, symbol));
}

napi_value BoardRowsOccupied(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: board rows");

    std::vector<std::string> rows;
    if (!ExtractBoardRowsArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    std::vector<std::string> squares;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] != CHESS_BOARD_OCCUPIED_CHAR) {
                continue;
            }
            int32_t file = static_cast<int32_t>(col);
            int32_t rank = CHESS_MAX_RANK_INDEX - static_cast<int32_t>(row);
            squares.push_back(BuildSquare(file, rank));
        }
    }
    std::sort(squares.begin(), squares.end());
    return CreateStringArrayValue(env, squares);
}

napi_value BoardRowCount(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: board rows");

    std::vector<std::string> rows;
    if (!ExtractBoardRowsArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    int32_t count = CHESS_OFFSET_ZERO;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] == CHESS_BOARD_OCCUPIED_CHAR) {
                ++count;
            }
        }
    }
    return CreateInt32Value(env, count);
}

napi_value BoardRowsFull(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: board rows");

    std::vector<std::string> rows;
    if (!ExtractBoardRowsArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    int32_t count = CHESS_OFFSET_ZERO;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] == CHESS_BOARD_OCCUPIED_CHAR) {
                ++count;
            }
        }
    }
    return CreateBoolValue(env, count == CHESS_SQUARE_COUNT);
}

napi_value BoardRowsEmpty(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: board rows");

    std::vector<std::string> rows;
    if (!ExtractBoardRowsArg(env, argv[ARG_INDEX_ZERO], rows)) {
        return nullptr;
    }

    int32_t count = CHESS_OFFSET_ZERO;
    for (size_t row = 0; row < rows.size(); ++row) {
        for (size_t col = 0; col < rows[row].size(); ++col) {
            if (rows[row][col] == CHESS_BOARD_OCCUPIED_CHAR) {
                ++count;
            }
        }
    }
    return CreateBoolValue(env, count == CHESS_OFFSET_ZERO);
}

napi_value BoundingRangeOfSquares(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: squares");

    std::vector<std::string> cells;
    if (!ExtractStringArrayArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }
    NAPI_ASSERT(env, !cells.empty(), "Cell list must not be empty");

    int32_t lowFile = CHESS_MAX_FILE_INDEX;
    int32_t highFile = CHESS_MIN_FILE_INDEX;
    int32_t lowRank = CHESS_MAX_RANK_INDEX;
    int32_t highRank = CHESS_MIN_RANK_INDEX;
    for (size_t i = 0; i < cells.size(); ++i) {
        int32_t file = CHESS_OFFSET_ZERO;
        int32_t rank = CHESS_OFFSET_ZERO;
        NAPI_ASSERT(env, ParseSquare(cells[i], file, rank), "Cells must be valid squares");
        if (file < lowFile) {
            lowFile = file;
        }
        if (file > highFile) {
            highFile = file;
        }
        if (rank < lowRank) {
            lowRank = rank;
        }
        if (rank > highRank) {
            highRank = rank;
        }
    }

    std::string range = BuildSquare(lowFile, lowRank);
    range += CHESS_RANGE_SEPARATOR_TEXT;
    range += BuildSquare(highFile, highRank);
    return CreateStringValue(env, range);
}

napi_status RegisterChessOpsFunctions(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("pawnAttackSquares", PawnAttackSquares),
        DECLARE_NAPI_FUNCTION("pawnPushSquares", PawnPushSquares),
        DECLARE_NAPI_FUNCTION("fileSquares", FileSquares),
        DECLARE_NAPI_FUNCTION("rankSquares", RankSquares),
        DECLARE_NAPI_FUNCTION("diagonalSquares", DiagonalSquares),
        DECLARE_NAPI_FUNCTION("edgeDistance", EdgeDistance),
        DECLARE_NAPI_FUNCTION("knightAttacks", KnightAttacks),
        DECLARE_NAPI_FUNCTION("kingAttacks", KingAttacks),
        DECLARE_NAPI_FUNCTION("lineSquares", LineSquares),
        DECLARE_NAPI_FUNCTION("rangeSquareCount", RangeSquareCount),
        DECLARE_NAPI_FUNCTION("fenPieceSquares", FenPieceSquares),
        DECLARE_NAPI_FUNCTION("fenPieceCount", FenPieceCount),
        DECLARE_NAPI_FUNCTION("fenOccupiedCount", FenOccupiedCount),
        DECLARE_NAPI_FUNCTION("fenRowStrings", FenRowStrings),
        DECLARE_NAPI_FUNCTION("fenIsValid", FenIsValid),
        DECLARE_NAPI_FUNCTION("fenEmptySquares", FenEmptySquares),
        DECLARE_NAPI_FUNCTION("fenCharAt", FenCharAt),
        DECLARE_NAPI_FUNCTION("boardRowsOccupied", BoardRowsOccupied),
        DECLARE_NAPI_FUNCTION("boardRowCount", BoardRowCount),
        DECLARE_NAPI_FUNCTION("boardRowsFull", BoardRowsFull),
        DECLARE_NAPI_FUNCTION("boardRowsEmpty", BoardRowsEmpty),
        DECLARE_NAPI_FUNCTION("boundingRangeOfSquares", BoundingRangeOfSquares),
    };
    return napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
}
