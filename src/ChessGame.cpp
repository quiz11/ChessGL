#include "ChessGame.h"
#include <cmath>

static PieceColor otherColor(PieceColor c) {
    return (c == PieceColor::White) ? PieceColor::Black : PieceColor::White;
}

ChessGame::ChessGame() {
    reset();
}

void ChessGame::reset() {
    for (auto& row : m_board)
        for (auto& cell : row)
            cell = Piece{};

    m_history.clear();
    m_capturedWhite.clear();
    m_capturedBlack.clear();
    m_turn = PieceColor::White;
    m_status = GameStatus::Playing;

    const PieceType back[8] = {
        PieceType::Rook, PieceType::Knight, PieceType::Bishop, PieceType::Queen,
        PieceType::King, PieceType::Bishop, PieceType::Knight, PieceType::Rook
    };
    int id = 0;
    for (int c = 0; c < 8; ++c) {
        m_board[0][c] = {back[c], PieceColor::White, id++};
        m_board[1][c] = {PieceType::Pawn, PieceColor::White, id++};
        m_board[7][c] = {back[c], PieceColor::Black, id++};
        m_board[6][c] = {PieceType::Pawn, PieceColor::Black, id++};
    }
}

std::vector<Square> ChessGame::pseudoMoves(Square from) const {
    std::vector<Square> moves;
    const Piece& p = at(from);
    if (p.empty()) return moves;

    auto tryAdd = [&](int r, int c) {
        if (r < 0 || r >= 8 || c < 0 || c >= 8) return false;
        if (m_board[r][c].empty()) {
            moves.push_back({r, c});
            return true;
        }
        if (m_board[r][c].color != p.color)
            moves.push_back({r, c});
        return false;
    };

    auto slide = [&](int dr, int dc) {
        for (int r = from.row + dr, c = from.col + dc; r >= 0 && r < 8 && c >= 0 && c < 8; r += dr, c += dc)
            if (!tryAdd(r, c)) break;
    };

    if (p.type == PieceType::Pawn) {
        int dir = (p.color == PieceColor::White) ? 1 : -1;
        int startRow = (p.color == PieceColor::White) ? 1 : 6;
        int r1 = from.row + dir;
        if (r1 >= 0 && r1 < 8 && m_board[r1][from.col].empty()) {
            moves.push_back({r1, from.col});
            int r2 = from.row + 2 * dir;
            if (from.row == startRow && m_board[r2][from.col].empty())
                moves.push_back({r2, from.col});
        }
        for (int dc : {-1, 1}) {
            int c = from.col + dc;
            if (r1 >= 0 && r1 < 8 && c >= 0 && c < 8 && !m_board[r1][c].empty() && m_board[r1][c].color != p.color)
                moves.push_back({r1, c});
        }
    } else if (p.type == PieceType::Knight) {
        const int jumps[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
        for (auto& j : jumps) tryAdd(from.row + j[0], from.col + j[1]);
    } else if (p.type == PieceType::Bishop) {
        slide(1, 1); slide(1, -1); slide(-1, 1); slide(-1, -1);
    } else if (p.type == PieceType::Rook) {
        slide(1, 0); slide(-1, 0); slide(0, 1); slide(0, -1);
    } else if (p.type == PieceType::Queen) {
        slide(1, 1); slide(1, -1); slide(-1, 1); slide(-1, -1);
        slide(1, 0); slide(-1, 0); slide(0, 1); slide(0, -1);
    } else if (p.type == PieceType::King) {
        for (int dr = -1; dr <= 1; ++dr)
            for (int dc = -1; dc <= 1; ++dc)
                if (dr != 0 || dc != 0) tryAdd(from.row + dr, from.col + dc);
    }
    return moves;
}

bool ChessGame::isSquareAttacked(int r, int c, PieceColor byColor) const {
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            const Piece& p = m_board[row][col];
            if (p.empty() || p.color != byColor) continue;
            if (p.type == PieceType::Pawn) {
                int dir = (byColor == PieceColor::White) ? 1 : -1;
                if (row + dir == r && std::abs(col - c) == 1) return true;
                continue;
            }
            for (const auto& sq : pseudoMoves({row, col}))
                if (sq.row == r && sq.col == c) return true;
        }
    }
    return false;
}

bool ChessGame::isInCheck(PieceColor color) const {
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c)
            if (!m_board[r][c].empty() && m_board[r][c].color == color && m_board[r][c].type == PieceType::King)
                return isSquareAttacked(r, c, otherColor(color));
    return false;
}

std::vector<Square> ChessGame::legalMoves(Square from) const {
    std::vector<Square> result;
    if (!from.valid()) return result;
    const Piece& p = at(from);
    if (p.empty() || p.color != m_turn) return result;

    ChessGame copy = *this;
    for (const auto& to : pseudoMoves(from)) {
        Piece savedTo = copy.m_board[to.row][to.col];
        copy.m_board[to.row][to.col] = p;
        copy.m_board[from.row][from.col] = Piece{};

        if (!copy.isInCheck(p.color))
            result.push_back(to);

        copy.m_board[from.row][from.col] = p;
        copy.m_board[to.row][to.col] = savedTo;
    }
    return result;
}

bool ChessGame::hasAnyLegalMove(PieceColor color) const {
    ChessGame copy = *this;
    copy.m_turn = color;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c)
            if (!copy.m_board[r][c].empty() && copy.m_board[r][c].color == color)
                if (!copy.legalMoves({r, c}).empty()) return true;
    return false;
}

void ChessGame::updateStatus() {
    bool check = isInCheck(m_turn);
    bool canMove = hasAnyLegalMove(m_turn);
    if (!canMove)
        m_status = check ? GameStatus::Checkmate : GameStatus::Stalemate;
    else
        m_status = check ? GameStatus::Check : GameStatus::Playing;
}

bool ChessGame::makeMove(Square from, Square to, Move& outMove) {
    if (m_status == GameStatus::Checkmate || m_status == GameStatus::Stalemate) return false;

    bool ok = false;
    for (const auto& sq : legalMoves(from))
        if (sq == to) ok = true;
    if (!ok) return false;

    Move mv{from, to, m_board[from.row][from.col], m_board[to.row][to.col]};
    if (!mv.captured.empty()) {
        if (mv.captured.color == PieceColor::White) m_capturedWhite.push_back(mv.captured);
        else m_capturedBlack.push_back(mv.captured);
    }

    m_board[to.row][to.col] = mv.moved;
    m_board[from.row][from.col] = Piece{};

    if (mv.moved.type == PieceType::Pawn && (to.row == 0 || to.row == 7))
        m_board[to.row][to.col].type = PieceType::Queen;

    m_history.push_back(mv);
    m_turn = otherColor(m_turn);
    updateStatus();
    outMove = mv;
    return true;
}

bool ChessGame::undo() {
    if (m_history.empty()) return false;
    Move mv = m_history.back();
    m_history.pop_back();

    m_board[mv.from.row][mv.from.col] = mv.moved;
    m_board[mv.to.row][mv.to.col] = mv.captured;

    if (!mv.captured.empty()) {
        if (mv.captured.color == PieceColor::White && !m_capturedWhite.empty()) m_capturedWhite.pop_back();
        if (mv.captured.color == PieceColor::Black && !m_capturedBlack.empty()) m_capturedBlack.pop_back();
    }

    m_turn = mv.moved.color;
    updateStatus();
    return true;
}
