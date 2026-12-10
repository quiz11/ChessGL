#pragma once

#include <array>
#include <vector>

enum class PieceType { None = 0, Pawn, Rook, Knight, Bishop, Queen, King };
enum class PieceColor { White = 0, Black = 1 };
enum class GameStatus { Playing, Check, Checkmate, Stalemate };

struct Piece {
    PieceType type = PieceType::None;
    PieceColor color = PieceColor::White;
    int id = -1;
    bool empty() const { return type == PieceType::None; }
};

struct Square {
    int row = -1;
    int col = -1;
    bool valid() const { return row >= 0 && row < 8 && col >= 0 && col < 8; }
    bool operator==(const Square& o) const { return row == o.row && col == o.col; }
};

struct Move {
    Square from;
    Square to;
    Piece moved;
    Piece captured;
};

class ChessGame {
public:
    ChessGame();
    void reset();

    const Piece& at(int r, int c) const { return m_board[r][c]; }
    const Piece& at(Square s) const { return m_board[s.row][s.col]; }
    PieceColor turn() const { return m_turn; }
    GameStatus status() const { return m_status; }

    std::vector<Square> legalMoves(Square from) const;
    bool makeMove(Square from, Square to, Move& outMove);
    bool undo();

    const std::vector<Piece>& capturedWhite() const { return m_capturedWhite; }
    const std::vector<Piece>& capturedBlack() const { return m_capturedBlack; }

private:
    std::array<std::array<Piece, 8>, 8> m_board;
    PieceColor m_turn = PieceColor::White;
    GameStatus m_status = GameStatus::Playing;
    std::vector<Move> m_history;
    std::vector<Piece> m_capturedWhite;
    std::vector<Piece> m_capturedBlack;

    std::vector<Square> pseudoMoves(Square from) const;
    bool isSquareAttacked(int r, int c, PieceColor byColor) const;
    bool isInCheck(PieceColor color) const;
    bool hasAnyLegalMove(PieceColor color) const;
    void updateStatus();
};
