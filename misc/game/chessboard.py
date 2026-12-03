from __future__ import annotations

import math
import tkinter as tk

ROWS, COLS = 4, 4
TOTAL_PIECES = ROWS * COLS
CELL_SIZE = 86
CELL_GAP = 14
GRID_LEFT = 45
GRID_TOP = 115

# (dr, dc): right, down-right, down, down-left
DIRECTIONS: list[tuple[int, int]] = [
    (0, 1),
    (1, 1),
    (1, 0),
    (1, -1),
]

Move = tuple[int, int] | tuple[int, int, int, int]

BG_COLOR = "#161a21"
PANEL_COLOR = "#222832"
CELL_EMPTY = "#1c212a"
CELL_OCCUPIED = "#2d3644"
CELL_SELECTED = "#ebb12d"
CELL_VALID_PAIR = "#389e70"
PIECE_COLOR = "#f2f5f9"
AI_LAST_BORDER = "#e45656"
HUMAN_LAST_BORDER = "#5fa5fa"
TEXT_MAIN = "#f0f4f8"
TEXT_MUTED = "#a2aebc"


def create_board() -> list[list[bool]]:
    return [[True for _ in range(COLS)] for _ in range(ROWS)]


def in_bounds(r: int, c: int) -> bool:
    return 0 <= r < ROWS and 0 <= c < COLS


def count_remaining(board: list[list[bool]]) -> int:
    return sum(1 for r in range(ROWS) for c in range(COLS) if board[r][c])


def get_legal_moves(board: list[list[bool]]) -> list[Move]:
    moves: list[Move] = []
    for r in range(ROWS):
        for c in range(COLS):
            if not board[r][c]:
                continue
            moves.append((r, c))
            for dr, dc in DIRECTIONS:
                nr, nc = r + dr, c + dc
                if in_bounds(nr, nc) and board[nr][nc]:
                    moves.append((r, c, nr, nc))
    return moves


def apply_move(board: list[list[bool]], move: Move) -> list[list[bool]]:
    nxt = [row[:] for row in board]
    if len(move) == 2:
        r, c = move
        nxt[r][c] = False
    else:
        r1, c1, r2, c2 = move
        nxt[r1][c1] = False
        nxt[r2][c2] = False
    return nxt


def board_key(board: list[list[bool]], is_maximizing: bool) -> tuple[int, bool]:
    mask = 0
    for r in range(ROWS):
        for c in range(COLS):
            if board[r][c]:
                mask |= 1 << (r * COLS + c)
    return (mask, is_maximizing)


def heuristic_score(board: list[list[bool]], depth: int) -> int:
    rem = count_remaining(board)
    parity_bonus = 15 if rem % 2 == 1 else -15
    pairs = 0
    for r in range(ROWS):
        for c in range(COLS):
            if board[r][c]:
                for dr, dc in DIRECTIONS:
                    nr, nc = r + dr, c + dc
                    if in_bounds(nr, nc) and board[nr][nc]:
                        pairs += 1
    return parity_bonus * 10 - pairs * 4 + depth


def minimax(
    board: list[list[bool]],
    depth: int,
    max_depth: int,
    alpha: int,
    beta: int,
    is_maximizing: bool,
    memo: dict[tuple[int, bool], tuple[int, Move | None]],
) -> tuple[int, Move | None]:
    if count_remaining(board) == 0:
        if is_maximizing:
            return 1000 + depth, None
        return -1000 - depth, None

    if depth >= max_depth:
        return heuristic_score(board, depth), None

    key = board_key(board, is_maximizing)
    if key in memo and memo[key][1] is not None:
        return memo[key]

    moves = get_legal_moves(board)
    moves.sort(key=lambda m: (len(m) != 4, m))
    best_move: Move | None = moves[0]

    if is_maximizing:
        best_val = -math.inf
        for move in moves:
            val, _ = minimax(apply_move(board, move), depth + 1, max_depth, alpha, beta, False, memo)
            if val > best_val:
                best_val = int(val)
                best_move = move
            alpha = max(alpha, best_val)
            if beta <= alpha:
                break
        memo[key] = (int(best_val), best_move)
        return int(best_val), best_move

    best_val = math.inf
    for move in moves:
        val, _ = minimax(apply_move(board, move), depth + 1, max_depth, alpha, beta, True, memo)
        if val < best_val:
            best_val = int(val)
            best_move = move
        beta = min(beta, best_val)
        if beta <= alpha:
            break
    memo[key] = (int(best_val), best_move)
    return int(best_val), best_move


def choose_ai_move(board: list[list[bool]]) -> Move:
    rem = count_remaining(board)
    max_depth = 16 if rem <= 10 else 6
    memo: dict[tuple[int, bool], tuple[int, Move | None]] = {}
    _, move = minimax(board, 0, max_depth, -10**9, 10**9, True, memo)
    assert move is not None
    return move


class TakeAwayApp:
    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.root.title("4x4 Take-Away Game (Last Piece Loses)")
        self.root.configure(bg=BG_COLOR)
        self.root.resizable(False, False)

        grid_w = COLS * CELL_SIZE + (COLS - 1) * CELL_GAP
        grid_h = ROWS * CELL_SIZE + (ROWS - 1) * CELL_GAP
        canvas_w = GRID_LEFT * 2 + grid_w
        canvas_h = GRID_TOP + grid_h + 125

        self.canvas = tk.Canvas(
            root,
            width=canvas_w,
            height=canvas_h,
            bg=BG_COLOR,
            highlightthickness=0,
        )
        self.canvas.pack()
        self.canvas.bind("<Button-1>", self.on_click)

        btn_frame = tk.Frame(root, bg=BG_COLOR)
        btn_frame.pack(pady=(0, 14))

        tk.Button(
            btn_frame,
            text="Restart (You First)",
            command=lambda: self.reset_game(True),
            bg="#3a76d6",
            fg=TEXT_MAIN,
            activebackground="#4e8aeb",
            activeforeground=TEXT_MAIN,
            relief="flat",
            padx=14,
            pady=6,
            font=("Arial", 10, "bold"),
        ).pack(side="left", padx=6)

        tk.Button(
            btn_frame,
            text="Restart (AI First)",
            command=lambda: self.reset_game(False),
            bg="#3a76d6",
            fg=TEXT_MAIN,
            activebackground="#4e8aeb",
            activeforeground=TEXT_MAIN,
            relief="flat",
            padx=14,
            pady=6,
            font=("Arial", 10, "bold"),
        ).pack(side="left", padx=6)

        self.board: list[list[bool]] = []
        self.human_turn = True
        self.selected: tuple[int, int] | None = None
        self.last_mover: str | None = None
        self.last_move: Move | None = None
        self.game_over = False
        self.status_text = ""
        self._ai_job: str | None = None

        self.reset_game(True)

    def reset_game(self, human_starts: bool) -> None:
        if self._ai_job is not None:
            self.root.after_cancel(self._ai_job)
            self._ai_job = None

        self.board = create_board()
        self.human_turn = human_starts
        self.selected = None
        self.last_mover = None
        self.last_move = None
        self.game_over = False
        self.status_text = (
            "Your turn: click a piece, or click a green neighbor to remove 2."
            if human_starts
            else "AI goes first..."
        )
        self.render()

        if not human_starts:
            self._ai_job = self.root.after(300, self.run_ai_turn)

    def cell_bounds(self, r: int, c: int) -> tuple[int, int, int, int]:
        x1 = GRID_LEFT + c * (CELL_SIZE + CELL_GAP)
        y1 = GRID_TOP + r * (CELL_SIZE + CELL_GAP)
        return x1, y1, x1 + CELL_SIZE, y1 + CELL_SIZE

    def cell_at_pos(self, x: int, y: int) -> tuple[int, int] | None:
        for r in range(ROWS):
            for c in range(COLS):
                x1, y1, x2, y2 = self.cell_bounds(r, c)
                if x1 <= x <= x2 and y1 <= y <= y2:
                    return (r, c)
        return None

    def commit_move(self, move: Move, actor: str) -> None:
        self.board = apply_move(self.board, move)
        self.last_mover = actor
        self.last_move = move
        self.selected = None

        if count_remaining(self.board) == 0:
            self.game_over = True
            if actor == "Human":
                self.status_text = "You took the last piece — AI WINS!"
            else:
                self.status_text = "AI took the last piece — YOU WIN!"
            self.render()
            return

        self.human_turn = actor == "AI"
        if self.human_turn:
            self.status_text = "Your turn: click a piece, or click a green neighbor to remove 2."
            self.render()
        else:
            self.status_text = "AI is thinking..."
            self.render()
            self._ai_job = self.root.after(300, self.run_ai_turn)

    def run_ai_turn(self) -> None:
        self._ai_job = None
        if self.game_over or self.human_turn:
            return
        move = choose_ai_move(self.board)
        self.commit_move(move, "AI")

    def on_click(self, event: tk.Event) -> None:
        if self.game_over or not self.human_turn:
            return
        clicked = self.cell_at_pos(event.x, event.y)
        if clicked is None:
            return

        r, c = clicked
        if self.selected is None:
            if self.board[r][c]:
                self.selected = (r, c)
                self.status_text = (
                    f"Selected ({r + 1}, {c + 1}). "
                    "Click again for 1 piece, or a green neighbor for 2."
                )
        else:
            sr, sc = self.selected
            if (r, c) == (sr, sc):
                self.commit_move((sr, sc), "Human")
            elif (r - sr, c - sc) in DIRECTIONS and self.board[r][c]:
                self.commit_move((sr, sc, r, c), "Human")
            elif self.board[r][c]:
                self.selected = (r, c)
                self.status_text = (
                    f"Switched to ({r + 1}, {c + 1}). "
                    "Click again for 1 piece, or a green neighbor for 2."
                )
            else:
                self.selected = None
                self.status_text = "Selection cleared. Click an active piece."

        self.render()

    def render(self) -> None:
        self.canvas.delete("all")
        grid_w = COLS * CELL_SIZE + (COLS - 1) * CELL_GAP
        grid_h = ROWS * CELL_SIZE + (ROWS - 1) * CELL_GAP

        self.canvas.create_text(
            GRID_LEFT,
            24,
            anchor="nw",
            text="4x4 Take-Away Game",
            fill=TEXT_MAIN,
            font=("Arial", 18, "bold"),
        )
        self.canvas.create_text(
            GRID_LEFT,
            56,
            anchor="nw",
            text="Remove 1 or 2 adjacent pieces (→, ↘, ↓, ↙). Last piece removed LOSES.",
            fill=TEXT_MUTED,
            font=("Arial", 10),
        )

        rem = count_remaining(self.board)
        self.canvas.create_text(
            GRID_LEFT + grid_w,
            28,
            anchor="ne",
            text=f"Pieces Left: {rem}/{TOTAL_PIECES}",
            fill=TEXT_MAIN,
            font=("Arial", 12, "bold"),
        )

        self.canvas.create_rectangle(
            GRID_LEFT - 12,
            GRID_TOP - 12,
            GRID_LEFT + grid_w + 12,
            GRID_TOP + grid_h + 12,
            fill=PANEL_COLOR,
            outline="",
        )

        valid_pairs: set[tuple[int, int]] = set()
        if self.selected is not None and self.human_turn and not self.game_over:
            sr, sc = self.selected
            for dr, dc in DIRECTIONS:
                nr, nc = sr + dr, sc + dc
                if in_bounds(nr, nc) and self.board[nr][nc]:
                    valid_pairs.add((nr, nc))

        last_cells: set[tuple[int, int]] = set()
        if self.last_move is not None:
            if len(self.last_move) == 2:
                last_cells.add((self.last_move[0], self.last_move[1]))
            else:
                last_cells.add((self.last_move[0], self.last_move[1]))
                last_cells.add((self.last_move[2], self.last_move[3]))

        for r in range(ROWS):
            for c in range(COLS):
                x1, y1, x2, y2 = self.cell_bounds(r, c)
                fill = CELL_OCCUPIED if self.board[r][c] else CELL_EMPTY

                if self.selected == (r, c):
                    fill = CELL_SELECTED
                elif (r, c) in valid_pairs:
                    fill = CELL_VALID_PAIR

                outline = ""
                width = 1
                if (r, c) in last_cells and not self.board[r][c]:
                    outline = AI_LAST_BORDER if self.last_mover == "AI" else HUMAN_LAST_BORDER
                    width = 2

                self.canvas.create_rectangle(x1, y1, x2, y2, fill=fill, outline=outline, width=width)

                if self.board[r][c]:
                    pad = 16
                    self.canvas.create_oval(
                        x1 + pad,
                        y1 + pad,
                        x2 - pad,
                        y2 - pad,
                        fill=PIECE_COLOR,
                        outline="",
                    )

        self.canvas.create_text(
            GRID_LEFT,
            GRID_TOP + grid_h + 24,
            anchor="nw",
            text=self.status_text,
            fill=TEXT_MAIN,
            font=("Arial", 11, "bold"),
        )


def main() -> None:
    root = tk.Tk()
    TakeAwayApp(root)
    root.mainloop()


if __name__ == "__main__":
    main()