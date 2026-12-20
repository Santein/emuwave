/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOMENICA_MATCH_H
#define DOMENICA_MATCH_H

#define TEAM_SIZE 5
#define KEY_HALF 13
#define KEY_COUNT 27
#define FIELD_LENGTH 180.0f
#define FIELD_WIDTH 110.0f
#define GOAL_NEAR 40.0f
#define GOAL_FAR 70.0f
#define BASE_R 5.2f
#define BALL_R 2.2f
#define STEP_MS 12u
#define MATCH_MS 90000u

typedef struct { float x, y; } Vec;
enum { FLICK, SHORT_PASS, LONG_PASS, LOW_SHOT, HARD_SHOT, TACKLE, SAVE_BALL, ADVANCE, FALL_BACK, REFORM };
typedef struct {
    Vec p, v, target;
    float power;
    uint8_t run, windup, action, pose, face;
} Piece;
typedef struct { Vec p, v; uint8_t spin; } Ball;

static const Vec formation[TEAM_SIZE] = {{13,55}, {40,31}, {40,79}, {69,42}, {64,69}};
typedef struct {
    Piece teams[2][TEAM_SIZE];
    Ball ball;
    uint32_t clock, tick, action_until;
    uint8_t score[2], chosen[2], advanced[2], active_side, playing, goal, goal_hold;
    const char *action;
} Match;
static Match match;
static uint8_t shake[2];

static float absf(float a) { return a < 0.0f ? -a : a; }
static float clampf(float a, float lo, float hi) { return a < lo ? lo : a > hi ? hi : a; }
static Vec add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y}; }
static Vec sub(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y}; }
static Vec scale(Vec a, float n) { return (Vec){a.x * n, a.y * n}; }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
static float length(Vec a)
{
    float x = absf(a.x), y = absf(a.y);
    return x > y ? x + 0.375f * y : y + 0.375f * x;
}

static Vec unit(Vec v)
{
    float d = length(v);
    if (d < 0.01f) return (Vec){1.0f,0.0f};
    d = 0.5f * (d + dot(v,v) / d);
    return scale(v, 1.0f / d);
}

static Vec starting_point(uint8_t side, uint8_t i)
{
    Vec p = formation[i];
    return side ? (Vec){FIELD_LENGTH - p.x, FIELD_WIDTH - p.y} : p;
}

static void match_message(const char *action, uint8_t side, uint32_t now)
{
    match.action = action;
    match.active_side = side;
    match.action_until = now + 1300u;
}

static void settle(Vec p, Piece *piece)
{
    piece->target = p;
    piece->action = REFORM;
    piece->windup = 0;
    piece->run = 85;
    piece->power = 1.7f;
}

static void kickoff(uint32_t now, uint8_t animate)
{
    for (uint8_t side = 0; side < 2; ++side) {
        for (uint8_t i = 0; i < TEAM_SIZE; ++i) {
            Piece *piece = &match.teams[side][i];
            Vec start = starting_point(side, i);
            if (animate) settle(start, piece);
            else *piece = (Piece){.p = start, .face = !side};
        }
        match.chosen[side] = 3;
        match.advanced[side] = 0;
    }
    match.ball = (Ball){.p = {90,55}};
    match.goal_hold = match.goal = 0;
    match_message("KICKOFF", match.active_side, now);
}

static void reset_match(uint32_t now)
{
    match = (Match){.tick = now};
    kickoff(now, 0);
}

static uint8_t nearest(uint8_t side, Vec p, uint8_t except)
{
    uint8_t best = 0;
    float distance = 1.0e9f;
    for (uint8_t i = 0; i < TEAM_SIZE; ++i) {
        if (i == except) continue;
        Vec d = sub(match.teams[side][i].p, p);
        float squared = dot(d,d);
        if (squared < distance) { distance = squared; best = i; }
    }
    return best;
}

static void flick(uint8_t side, uint8_t i, uint8_t action, uint8_t strength)
{
    Piece *piece = &match.teams[side][i];
    piece->action = action;
    piece->power = (1.10f + strength * 0.016f + settings.force * 0.015f);
    if (action == SAVE_BALL) piece->power *= 1.24f;
    piece->windup = action == SAVE_BALL ? 1 : 4;
    piece->run = 58;
    piece->pose = 9;
    match.chosen[side] = i;
}

static void team_command(uint8_t side, uint8_t command, uint8_t velocity, uint32_t now)
{
    static const char *const roles[] = {"KEEPER","TOP DEFENDER","BOTTOM DEFENDER","TOP FORWARD","BOTTOM FORWARD"};
    static const char *const actions[] = {"SHORT PASS","LONG PASS","LOW SHOT","POWER SHOT",
                                         "INTERCEPT","SAVE","PUSH UP","DROP BACK"};
    if (match.goal_hold || match.clock >= MATCH_MS) return;
    if (command < TEAM_SIZE) {
        flick(side, command, FLICK, velocity);
        match_message(roles[command], side, now);
        return;
    }
    uint8_t action = command - TEAM_SIZE + SHORT_PASS;
    match_message(actions[action - SHORT_PASS], side, now);
    if (action == ADVANCE || action == FALL_BACK) {
        match.advanced[side] = action == ADVANCE;
        for (uint8_t i = 0; i < TEAM_SIZE; ++i) {
            Vec p = starting_point(side, i);
            if (action == ADVANCE && i) p.x += side ? -31.0f : 31.0f;
            settle(p, &match.teams[side][i]);
        }
        sound_event(SFX_SLIDE, 48, side ? 100 : 27);
        return;
    }
    uint8_t i = action == SAVE_BALL ? 0 : nearest(side, match.ball.p, 255);
    flick(side, i, action, velocity);
}

static uint8_t pan_at(float x) { return (uint8_t)clampf(15.0f + x * 0.54f, 0.0f, 127.0f); }

static void kick_ball(Piece *p, uint8_t side, uint8_t i, Vec normal)
{
    Ball *ball = &match.ball;
    Vec target = add(ball->p, normal);
    float force = p->power;
    float direction = side ? -1.0f : 1.0f;
    switch (p->action) {
    case SHORT_PASS: {
        uint8_t receiver = nearest(side, add(ball->p,(Vec){direction * 20.0f,0}), i);
        target = match.teams[side][receiver].p;
        force *= clampf(0.35f + length(sub(target, ball->p)) * 0.020f, 0.6f, 1.4f);
        break;
    }
    case LONG_PASS: {
        uint8_t receiver = nearest(side, add(ball->p,(Vec){direction * 60.0f,0}), i);
        target = match.teams[side][receiver].p;
        force *= clampf(0.55f + length(sub(target,ball->p)) * 0.018f, 1.3f, 2.0f);
        break;
    }
    case LOW_SHOT: case HARD_SHOT:
        target = (Vec){side ? -10.0f : FIELD_LENGTH + 10.0f, p->action == LOW_SHOT ? 63.0f : 48.0f};
        force *= p->action == LOW_SHOT ? 1.65f : 2.55f;
        break;
    case TACKLE:
        target = add(ball->p, (Vec){direction * 14.0f, ball->p.y < 55.0f ? -8.0f : 8.0f});
        force *= 0.70f;
        break;
    case SAVE_BALL:
        target = (Vec){side ? 80.0f : 100.0f, ball->p.y < 55.0f ? 5.0f : 105.0f};
        force *= 1.25f;
        break;
    default: {
        if (length(sub(target,ball->p)) < 0.1f) target = add(ball->p, (Vec){direction,0});
        Vec goal = unit(sub((Vec){side ? 0 : FIELD_LENGTH, 55}, ball->p));
        float aim = settings.aim * 0.003f + settings.control * 0.1f;
        target = add(ball->p, add(scale(unit(sub(target,ball->p)), 1.0f - aim), scale(goal, aim)));
        force *= 1.32f;
        break;
    }
    }
    Vec kick = unit(sub(target, ball->p));
    ball->v = scale(kick, clampf(force, 1.25f, 7.5f));
    p->v = scale(unit(p->v), 1.15f);
    p->run = 0;
    p->pose = 7;
    sound_event(SFX_BALL, (uint8_t)clampf(57 + force * 9.0f,0,127), pan_at(ball->p.x));
}

static void move_piece(Piece *p, uint8_t side, uint8_t i)
{
    if (p->pose) --p->pose;
    if (p->windup) {
        --p->windup;
        if (p->windup) {
            p->v = scale(p->v, 0.6f);
            return;
        }
        sound_event(SFX_FLICK, (uint8_t)(52 + p->power * 15.0f), pan_at(p->p.x));
        sound_event(SFX_SLIDE, (uint8_t)(24 + p->power * 6.0f), pan_at(p->p.x));
    }

    if (p->run) {
        --p->run;
        Vec target = p->action == REFORM ? p->target : match.ball.p;
        if (p->action == TACKLE) target = add(target,scale(match.ball.v,2.0f));
        if (p->action == SAVE_BALL) {
            target.x = clampf(target.x, side ? 135.0f : 9.0f, side ? 171.0f : 45.0f);
            target.y = clampf(target.y, 26.0f, 84.0f);
        }
        Vec d = sub(target, p->p);
        float distance = length(d);
        if (p->action == REFORM && distance < 1.5f) {
            p->run = 0;
            p->v = (Vec){0,0};
        } else {
            Vec desired = scale(unit(d), clampf(distance * 0.55f, 0.1f, p->power));
            float turn = p->action == REFORM ? 0.34f :
                         0.18f + settings.aim * 0.0022f + settings.control * 0.07f;
            p->v = add(scale(p->v,1.0f - turn),scale(desired,turn));
        }
    } else {
        p->v = scale(p->v, 0.85f);
        if ((settings.switches & SUPPORT) && !match.goal_hold && length(p->v) < 0.10f) {
            Vec home = starting_point(side,i);
            if (i && match.advanced[side]) home.x += side ? -31.0f : 31.0f;
            float reach = i == 0 ? 0.07f : 0.27f;
            home.x += (match.ball.p.x - 90.0f) * reach;
            home.y += (match.ball.p.y - 55.0f) * reach;
            Vec d = sub(home,p->p);
            if (length(d) > 3.0f) p->v = scale(unit(d), (i ? 0.22f : 0.12f) + settings.support * 0.005f);
        }
    }
    if (absf(p->v.x) > 0.18f) p->face = p->v.x > 0;
    p->p = add(p->p, p->v);
    p->p.x = clampf(p->p.x, BASE_R, FIELD_LENGTH - BASE_R);
    p->p.y = clampf(p->p.y, BASE_R, FIELD_WIDTH - BASE_R);
}

static void collide_pieces(Piece *a, Piece *b)
{
    Vec d = sub(b->p,a->p);
    if (dot(d,d) >= 4 * BASE_R * BASE_R) return;
    Vec n = unit(d);
    float overlap = (2 * BASE_R - length(d)) * 0.58f;
    a->p = sub(a->p,scale(n,overlap));
    b->p = add(b->p,scale(n,overlap));
    float speed = dot(sub(a->v,b->v),n);
    if (speed <= 0.2f) return;
    Vec momentum = scale(n, speed * 0.60f);
    a->v = sub(a->v,momentum);
    b->v = add(b->v,momentum);
    if (speed > 1.45f) {
        a->pose = b->pose = 6;
        sound_event(SFX_CLACK, (uint8_t)clampf(speed * 24.0f, 0, 115), pan_at(a->p.x));
    }
}

static void collide_ball(Piece *p, uint8_t side, uint8_t i)
{
    Ball *ball = &match.ball;
    Vec d = sub(ball->p,p->p);
    float min = BASE_R + BALL_R;
    if (dot(d,d) >= min * min) return;
    Vec n = unit(d);
    ball->p = add(p->p,scale(n,min + 0.35f));
    if (p->run && !p->windup && p->action != REFORM) {
        kick_ball(p, side, i, n);
        return;
    }
    float speed = dot(sub(p->v,ball->v),n);
    if (speed <= 0.2f) return;
    ball->v = add(ball->v, scale(n, speed * 1.55f));
    ball->v = scale(unit(ball->v), clampf(length(ball->v),0,7.5f));
    if (speed > 0.75f) {
        p->pose = 6;
        sound_event(SFX_BALL, (uint8_t)clampf(speed * 21.0f,38,120), pan_at(ball->p.x));
    }
}

static void post_contact(Vec post)
{
    Ball *ball = &match.ball;
    Vec d = sub(ball->p,post);
    float radius = BALL_R + 1.65f;
    if (dot(d,d) >= radius * radius) return;
    Vec n = unit(d);
    ball->p = add(post,scale(n,radius + 0.2f));
    float speed = dot(ball->v,n);
    if (speed >= 0.0f) return;
    ball->v = sub(ball->v,scale(n,1.86f * speed));
    shake[post.x>90]=19;
    sound_event(SFX_POST, 108, pan_at(post.x));
}

static void ball_step(uint32_t now)
{
    Ball *ball = &match.ball;
    float speed = length(ball->v);
    if (speed < 0.038f) { ball->v = (Vec){0,0}; return; }
    /* Two integration steps keep fast shots from jumping past a post or base. */
    for (uint8_t j = 0; j < 2; ++j) {
        ball->p = add(ball->p,scale(ball->v,0.5f));
        for (uint8_t side = 0; side < 2; ++side)
            for (uint8_t i = 0; i < TEAM_SIZE; ++i) collide_ball(&match.teams[side][i], side, i);
        if (ball->p.y < BALL_R || ball->p.y > FIELD_WIDTH - BALL_R) {
            ball->p.y = clampf(ball->p.y,BALL_R,FIELD_WIDTH - BALL_R);
            ball->v.y *= -0.69f;
            sound_event(SFX_CLACK, 55, pan_at(ball->p.x));
        }
        if (ball->p.x < 11.0f || ball->p.x > FIELD_LENGTH - 11.0f) {
            float end = ball->p.x < 11.0f ? 0 : FIELD_LENGTH;
            post_contact((Vec){end,GOAL_NEAR});
            post_contact((Vec){end,GOAL_FAR});
            if (ball->p.y > GOAL_NEAR + BALL_R && ball->p.y < GOAL_FAR - BALL_R) {
                if (ball->p.x < -BALL_R || ball->p.x > FIELD_LENGTH + BALL_R) {
                    uint8_t scorer = ball->p.x < 0;
                    if (match.score[scorer] < 99) ++match.score[scorer];
                    match.goal = scorer;
                    match.goal_hold = 104;
                    ball->p.x = scorer ? -6.0f : FIELD_LENGTH + 6.0f;
                    ball->v = (Vec){0,0};
                    match_message("GOAL!", scorer, now);
                    sound_event(SFX_NET, 114, pan_at(end));
                    sound_event(SFX_ROAR, 124, 64);
                    for (uint8_t i = 1; i < TEAM_SIZE; ++i) {
                        Piece *p = &match.teams[scorer][i];
                        settle(add(p->p,(Vec){scorer ? -7.0f : 7.0f, p->p.y < 55 ? 6.0f : -6.0f}),p);
                        p->pose = 18;
                    }
                    return;
                }
            } else if (ball->p.x < BALL_R || ball->p.x > FIELD_LENGTH - BALL_R) {
                ball->p.x = clampf(ball->p.x,BALL_R,FIELD_LENGTH - BALL_R);
                ball->v.x *= -0.67f;
                sound_event(SFX_CLACK, 62, pan_at(end));
            }
        }
    }
    ball->v = scale(ball->v,0.983f - settings.friction * 0.00040f);
    ball->spin += (uint8_t)clampf(speed * 4.0f, 1, 23);
}

static void match_step(uint32_t now)
{
    for(int s=0;s<2;s++)if(shake[s])--shake[s];
    if (match.playing && !match.goal_hold) {
        match.clock += STEP_MS;
        if (match.clock >= MATCH_MS) {
            match.clock = MATCH_MS;
            match.playing = 0;
            sound_event(SFX_WHISTLE, 105, 64);
        }
    }
    if (!match.playing) return;
    for (uint8_t a = 0; a < 2 * TEAM_SIZE; ++a) {
        Piece *p = &match.teams[a / TEAM_SIZE][a % TEAM_SIZE];
        move_piece(p, a / TEAM_SIZE, a % TEAM_SIZE);
        for (uint8_t b = 0; b < a; ++b) collide_pieces(&match.teams[b / TEAM_SIZE][b % TEAM_SIZE], p);
        if (!match.goal_hold) collide_ball(p, a / TEAM_SIZE, a % TEAM_SIZE);
    }
    if (match.goal_hold) {
        if (--match.goal_hold == 0) kickoff(now, 1);
    } else {
        ball_step(now);
    }
}

static void advance_match(uint32_t now)
{
    if (now - match.tick > 240u) match.tick = now - 240u;
    while (now - match.tick >= STEP_MS) {
        match.tick += STEP_MS;
        match_step(match.tick);
    }
}

#endif
