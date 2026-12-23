import math
import sys
import pygame

# --- Constants ---
WIDTH, HEIGHT = 1100, 620
FPS = 60

TABLE_MARGIN_X = 90
TABLE_MARGIN_Y = 110
TABLE_W = WIDTH - 2 * TABLE_MARGIN_X
TABLE_H = HEIGHT - 2 * TABLE_MARGIN_Y - 30
TABLE_LEFT = TABLE_MARGIN_X
TABLE_TOP = TABLE_MARGIN_Y
TABLE_RIGHT = TABLE_LEFT + TABLE_W
TABLE_BOTTOM = TABLE_TOP + TABLE_H

BALL_RADIUS = 14
POCKET_RADIUS = 24
MAX_SHOT_POWER = 24.0
FRICTION = 0.988          # Per-frame velocity damping (~60 FPS)
MIN_SPEED = 0.06          # Stop threshold
SUBSTEPS = 4              # Physics substeps per frame for stable collisions

# Colors
BG_COLOR = (24, 27, 32)
RAIL_COLOR = (78, 42, 20)
RAIL_HIGHLIGHT = (108, 60, 30)
FELT_COLOR = (22, 110, 62)
FELT_LIGHT = (28, 128, 72)
POCKET_COLOR = (12, 14, 16)
TEXT_COLOR = (238, 242, 246)
SUBTEXT_COLOR = (165, 175, 188)

# Classic pool ball colors (1-7 solids, 8-ball, 9-15 stripes)
BALL_COLORS = {
    0: (248, 248, 245),  # Cue ball
    1: (242, 196, 25),   # 1 - Yellow
    2: (28, 92, 204),    # 2 - Blue
    3: (214, 42, 42),    # 3 - Red
    4: (118, 42, 168),   # 4 - Purple
    5: (238, 112, 24),   # 5 - Orange
    6: (24, 140, 74),    # 6 - Green
    7: (132, 28, 42),    # 7 - Maroon
    8: (22, 22, 26),     # 8 - Black
    9: (242, 196, 25),   # 9 - Yellow stripe
    10: (28, 92, 204),   # 10 - Blue stripe
    11: (214, 42, 42),   # 11 - Red stripe
    12: (118, 42, 168),  # 12 - Purple stripe
    13: (238, 112, 24),  # 13 - Orange stripe
    14: (24, 140, 74),   # 14 - Green stripe
    15: (132, 28, 42),   # 15 - Maroon stripe
}


class Ball:
    def __init__(self, number: int, x: float, y: float):
        self.number = number
        self.x = x
        self.y = y
        self.vx = 0.0
        self.vy = 0.0
        self.radius = BALL_RADIUS
        self.pocketed = False
        self.is_striped = number >= 9
        self.color = BALL_COLORS.get(number, (200, 200, 200))

    @property
    def speed(self) -> float:
        return math.hypot(self.vx, self.vy)

    def stop(self) -> None:
        self.vx = 0.0
        self.vy = 0.0

    def draw(self, surface: pygame.Surface, font: pygame.font.Font) -> None:
        if self.pocketed:
            return

        cx, cy = int(round(self.x)), int(round(self.y))

        # Subtle drop shadow
        pygame.draw.circle(surface, (12, 62, 34), (cx + 2, cy + 3), self.radius)

        # Base ball
        pygame.draw.circle(surface, self.color, (cx, cy), self.radius)

        # Stripe band for balls 9-15
        if self.is_striped:
            pygame.draw.circle(surface, (248, 248, 245), (cx, cy), self.radius)
            clip_rect = pygame.Rect(cx - self.radius, cy - 6, self.radius * 2, 12)
            prev_clip = surface.get_clip()
            surface.set_clip(clip_rect)
            pygame.draw.circle(surface, self.color, (cx, cy), self.radius)
            surface.set_clip(prev_clip)

        # Number badge for numbered balls
        if self.number != 0:
            pygame.draw.circle(surface, (248, 248, 245), (cx, cy), 6)
            label = font.render(str(self.number), True, (18, 18, 20))
            surface.blit(label, label.get_rect(center=(cx, cy)))

        # Specular highlight & outline
        pygame.draw.circle(surface, (255, 255, 255), (cx - 4, cy - 4), 2)
        pygame.draw.circle(surface, (18, 20, 22), (cx, cy), self.radius, 1)


def get_pockets() -> list[tuple[float, float]]:
    mid_x = (TABLE_LEFT + TABLE_RIGHT) / 2.0
    return [
        (TABLE_LEFT + 4, TABLE_TOP + 4),
        (mid_x, TABLE_TOP - 2),
        (TABLE_RIGHT - 4, TABLE_TOP + 4),
        (TABLE_LEFT + 4, TABLE_BOTTOM - 4),
        (mid_x, TABLE_BOTTOM + 2),
        (TABLE_RIGHT - 4, TABLE_BOTTOM - 4),
    ]


def rack_balls() -> list[Ball]:
    balls: list[Ball] = []

    # Cue ball on the left head string spot
    cue_x = TABLE_LEFT + TABLE_W * 0.25
    cue_y = (TABLE_TOP + TABLE_BOTTOM) / 2.0
    balls.append(Ball(0, cue_x, cue_y))

    # Standard 15-ball triangle rack on the right foot spot
    rack_x = TABLE_LEFT + TABLE_W * 0.70
    rack_y = (TABLE_TOP + TABLE_BOTTOM) / 2.0
    spacing = BALL_RADIUS * 2.04
    row_dx = spacing * math.cos(math.radians(30))

    # Classic arrangement with 8-ball in the center (row 2, index 1)
    rack_order = [
        [1],
        [2, 9],
        [3, 8, 10],
        [4, 14, 7, 11],
        [5, 12, 15, 13, 6],
    ]

    for row_idx, row_nums in enumerate(rack_order):
        x = rack_x + row_idx * row_dx
        start_y = rack_y - (len(row_nums) - 1) * spacing / 2.0
        for col_idx, num in enumerate(row_nums):
            y = start_y + col_idx * spacing
            balls.append(Ball(num, x, y))

    return balls


def all_balls_stopped(balls: list[Ball]) -> bool:
    return all(b.pocketed or b.speed == 0.0 for b in balls)


def resolve_ball_collision(b1: Ball, b2: Ball) -> None:
    dx = b2.x - b1.x
    dy = b2.y - b1.y
    dist = math.hypot(dx, dy)
    min_dist = b1.radius + b2.radius

    if dist == 0.0 or dist >= min_dist:
        return

    nx = dx / dist
    ny = dy / dist

    # Separate overlapping balls equally
    overlap = (min_dist - dist) * 0.5
    b1.x -= nx * overlap
    b1.y -= ny * overlap
    b2.x += nx * overlap
    b2.y += ny * overlap

    # Relative velocity along collision normal
    dvx = b2.vx - b1.vx
    dvy = b2.vy - b1.vy
    vel_along_normal = dvx * nx + dvy * ny

    # Balls moving apart
    if vel_along_normal > 0.0:
        return

    restitution = 0.96
    impulse = -(1.0 + restitution) * vel_along_normal * 0.5  # Equal mass

    b1.vx -= impulse * nx
    b1.vy -= impulse * ny
    b2.vx += impulse * nx
    b2.vy += impulse * ny


def step_physics(balls: list[Ball], pockets: list[tuple[float, float]]) -> tuple[bool, bool]:
    """Advance physics by one frame. Returns (cue_pocketed, eight_ball_pocketed)."""
    cue_pocketed = False
    eight_pocketed = False

    cue_ball = balls[0]

    for _ in range(SUBSTEPS):
        dt_scale = 1.0 / SUBSTEPS

        for b in balls:
            if b.pocketed:
                continue
            b.x += b.vx * dt_scale
            b.y += b.vy * dt_scale

            # Cushion collisions
            e = 0.84
            if b.x - b.radius < TABLE_LEFT:
                b.x = TABLE_LEFT + b.radius
                b.vx = abs(b.vx) * e
            elif b.x + b.radius > TABLE_RIGHT:
                b.x = TABLE_RIGHT - b.radius
                b.vx = -abs(b.vx) * e

            if b.y - b.radius < TABLE_TOP:
                b.y = TABLE_TOP + b.radius
                b.vy = abs(b.vy) * e
            elif b.y + b.radius > TABLE_BOTTOM:
                b.y = TABLE_BOTTOM - b.radius
                b.vy = -abs(b.vy) * e

        # Ball-to-ball collisions
        active_balls = [b for b in balls if not b.pocketed]
        for i in range(len(active_balls)):
            for j in range(i + 1, len(active_balls)):
                resolve_ball_collision(active_balls[i], active_balls[j])

        # Pocket checks
        for b in active_balls:
            for px, py in pockets:
                if math.hypot(b.x - px, b.y - py) < POCKET_RADIUS:
                    b.pocketed = True
                    b.stop()
                    if b.number == 0:
                        cue_pocketed = True
                    elif b.number == 8:
                        eight_pocketed = True
                    break

    # Apply rolling friction once per frame
    for b in balls:
        if b.pocketed:
            continue
        b.vx *= FRICTION
        b.vy *= FRICTION
        if b.speed < MIN_SPEED:
            b.stop()

    # Respawn cue ball if scratched and motion has settled
    if cue_ball.pocketed and all_balls_stopped(balls):
        cue_ball.pocketed = False
        cue_ball.x = TABLE_LEFT + TABLE_W * 0.25
        cue_ball.y = (TABLE_TOP + TABLE_BOTTOM) / 2.0
        cue_ball.stop()

    return cue_pocketed, eight_pocketed


def draw_table(surface: pygame.Surface, pockets: list[tuple[float, float]]) -> None:
    surface.fill(BG_COLOR)

    # Outer wooden rail
    rail_rect = pygame.Rect(
        TABLE_LEFT - 36,
        TABLE_TOP - 36,
        TABLE_W + 72,
        TABLE_H + 72,
    )
    pygame.draw.rect(surface, RAIL_COLOR, rail_rect, border_radius=22)
    pygame.draw.rect(surface, RAIL_HIGHLIGHT, rail_rect, width=3, border_radius=22)

    # Playing surface (felt)
    felt_rect = pygame.Rect(TABLE_LEFT, TABLE_TOP, TABLE_W, TABLE_H)
    pygame.draw.rect(surface, FELT_COLOR, felt_rect, border_radius=6)

    # Subtle head string line
    head_x = TABLE_LEFT + TABLE_W * 0.25
    pygame.draw.line(
        surface,
        FELT_LIGHT,
        (head_x, TABLE_TOP + 6),
        (head_x, TABLE_BOTTOM - 6),
        2,
    )

    # Pockets
    for px, py in pockets:
        pygame.draw.circle(surface, POCKET_COLOR, (int(px), int(py)), POCKET_RADIUS)
        pygame.draw.circle(surface, (45, 28, 16), (int(px), int(py)), POCKET_RADIUS, 3)


def draw_aim_guide(
    surface: pygame.Surface,
    cue_ball: Ball,
    mouse_pos: tuple[int, int],
    balls: list[Ball],
    power_ratio: float,
) -> None:
    if cue_ball.pocketed:
        return

    mx, my = mouse_pos
    dx = mx - cue_ball.x
    dy = my - cue_ball.y
    dist = math.hypot(dx, dy)
    if dist < 1.0:
        return

    # Aim from cue ball toward cursor
    dir_x = dx / dist
    dir_y = dy / dist

    # Aim ray until hitting a ball or cushion
    max_ray = 420.0
    step = 4.0
    hit_x, hit_y = cue_ball.x, cue_ball.y
    for d in range(1, int(max_ray / step) + 1):
        tx = cue_ball.x + dir_x * d * step
        ty = cue_ball.y + dir_y * d * step
        hit_x, hit_y = tx, ty

        if tx - cue_ball.radius <= TABLE_LEFT or tx + cue_ball.radius >= TABLE_RIGHT:
            break
        if ty - cue_ball.radius <= TABLE_TOP or ty + cue_ball.radius >= TABLE_BOTTOM:
            break

        collided = False
        for other in balls:
            if other is cue_ball or other.pocketed:
                continue
            if math.hypot(tx - other.x, ty - other.y) <= cue_ball.radius + other.radius:
                collided = True
                break
        if collided:
            break

    pygame.draw.line(
        surface,
        (245, 245, 240),
        (int(cue_ball.x), int(cue_ball.y)),
        (int(hit_x), int(hit_y)),
        2,
    )
    pygame.draw.circle(surface, (245, 245, 240), (int(hit_x), int(hit_y)), cue_ball.radius, 1)

    # Pull-back cue stick indicator
    pull_dist = 18 + power_ratio * 95
    stick_start_x = cue_ball.x - dir_x * pull_dist
    stick_start_y = cue_ball.y - dir_y * pull_dist
    stick_end_x = cue_ball.x - dir_x * (pull_dist + 150)
    stick_end_y = cue_ball.y - dir_y * (pull_dist + 150)

    pygame.draw.line(
        surface,
        (212, 162, 106),
        (int(stick_start_x), int(stick_start_y)),
        (int(stick_end_x), int(stick_end_y)),
        7,
    )


def main() -> None:
    pygame.init()
    screen = pygame.display.set_mode((WIDTH, HEIGHT))
    pygame.display.set_caption("Python Billiards")
    clock = pygame.time.Clock()

    ball_font = pygame.font.SysFont("arial", 10, bold=True)
    hud_font = pygame.font.SysFont("arial", 18, bold=True)
    small_font = pygame.font.SysFont("arial", 15)

    pockets = get_pockets()
    balls = rack_balls()
    cue_ball = balls[0]

    charging = False
    charge_start_ms = 0
    shots = 0
    status_msg = "Aim with mouse · Hold Left Click to charge shot · R to re-rack"
    game_over = False

    while True:
        now_ms = pygame.time.get_ticks()
        mouse_pos = pygame.mouse.get_pos()

        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                pygame.quit()
                sys.exit()

            if event.type == pygame.KEYDOWN:
                if event.key == pygame.K_r:
                    balls = rack_balls()
                    cue_ball = balls[0]
                    charging = False
                    shots = 0
                    game_over = False
                    status_msg = "Table re-racked! Aim with mouse and hold Left Click."

            if event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
                if not game_over and all_balls_stopped(balls) and not cue_ball.pocketed:
                    charging = True
                    charge_start_ms = now_ms

            if event.type == pygame.MOUSEBUTTONUP and event.button == 1:
                if charging:
                    charging = False
                    hold_sec = min((now_ms - charge_start_ms) / 1000.0, 1.5)
                    power_ratio = hold_sec / 1.5
                    speed = max(2.0, power_ratio * MAX_SHOT_POWER)

                    dx = mouse_pos[0] - cue_ball.x
                    dy = mouse_pos[1] - cue_ball.y
                    dist = math.hypot(dx, dy)
                    if dist > 0.5:
                        cue_ball.vx = (dx / dist) * speed
                        cue_ball.vy = (dy / dist) * speed
                        shots += 1
                        status_msg = "Balls in motion..."

        cue_pocketed, eight_pocketed = step_physics(balls, pockets)

        if not game_over:
            if eight_pocketed:
                remaining_objects = [b for b in balls[1:] if not b.pocketed]
                if len(remaining_objects) == 0 and not cue_pocketed:
                    status_msg = f"You sank the 8-ball and cleared the table in {shots} shots! Press R to play again."
                else:
                    status_msg = "8-ball pocketed! Game over — press R to re-rack."
                game_over = True
            elif cue_pocketed:
                status_msg = "Scratch! Cue ball returned to head spot."
            elif all_balls_stopped(balls) and shots > 0:
                pocketed_count = sum(1 for b in balls[1:] if b.pocketed)
                status_msg = f"Pocketed: {pocketed_count}/15 · Shots: {shots} · Aim and hold Left Click"

        draw_table(screen, pockets)

        power_ratio = 0.0
        if charging:
            hold_sec = min((now_ms - charge_start_ms) / 1000.0, 1.5)
            power_ratio = hold_sec / 1.5

        if not game_over and all_balls_stopped(balls):
            draw_aim_guide(screen, cue_ball, mouse_pos, balls, power_ratio)

        for b in balls:
            b.draw(screen, ball_font)

        # Top HUD
        pocketed_total = sum(1 for b in balls[1:] if b.pocketed)
        hud_text = hud_font.render(
            f"Balls Pocketed: {pocketed_total}/15    |    Shots: {shots}",
            True,
            TEXT_COLOR,
        )
        screen.blit(hud_text, (TABLE_LEFT - 36, 28))

        # Power meter bar when charging
        bar_w, bar_h = 220, 14
        bar_x = TABLE_RIGHT + 36 - bar_w
        bar_y = 32
        pygame.draw.rect(screen, (45, 52, 62), (bar_x, bar_y, bar_w, bar_h), border_radius=4)
        if power_ratio > 0:
            fill_color = (
                int(60 + 195 * power_ratio),
                int(210 - 140 * power_ratio),
                65,
            )
            pygame.draw.rect(
                screen,
                fill_color,
                (bar_x, bar_y, int(bar_w * power_ratio), bar_h),
                border_radius=4,
            )
        pygame.draw.rect(screen, (110, 122, 138), (bar_x, bar_y, bar_w, bar_h), width=1, border_radius=4)

        # Bottom status bar
        status_surf = small_font.render(status_msg, True, SUBTEXT_COLOR)
        screen.blit(status_surf, (TABLE_LEFT - 36, HEIGHT - 42))

        pygame.display.flip()
        clock.tick(FPS)


if __name__ == "__main__":
    main()