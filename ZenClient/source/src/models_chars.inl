// ZenClient - own characters for Granny's skeleton, built from simple shapes. Part of models.cpp.
// Front is -Y, up is +Z, her left is -X (see models.hpp). Every character is an invention of ZenClient.

struct Suit {
    int torso = 0, sleeve = 0, hand = 1, leg = 2, shoe = 3;     // tiles
    float wide = 1, deep = 1, belly = 0, arm = 1, legs = 1;
    float cuff = 0;                                             // extra radius of the sleeve at the wrist
    bool fingers = true;
};

static void Torso(Maker& k, const Suit& s) {
    k.tile = s.torso;
    std::vector<Ring> rs;
    static const float t[][3] = {{106, 9, 8}, {109, 15, 11}, {116, 17.5f, 12.5f}, {126, 17, 12}, {138, 17.5f, 12}, {150, 19.5f, 12.8f}, {160, 21.5f, 13}, {169, 22.5f, 12.5f}, {176, 20, 11}, {181, 14.5f, 9}, {185, 9, 7.5f}};
    for (auto& a : t) {
        float b = s.belly * std::exp(-(a[0] - 134) * (a[0] - 134) / 420.f);
        rs.push_back({{0, 2.8f - b * 0.62f, a[0]}, {a[1] * s.wide + b * 0.62f, 0, 0}, {0, a[2] * s.deep + b * 0.72f, 0}, 2.3f});
    }
    k.Tube(rs, 28, TorsoW);
}
static void Neck(Maker& k, int tile, float r = 7) {
    k.tile = tile;
    k.Stack({{178, r + 2, r + 1, 3}, {186, r, r, 2.6f}, {203, r, r, 1.5f}}, TorsoW, 16);
}
static void Arms(Maker& k, const Suit& s) {
    for (auto& d : kSide) {
        V S = Joint(d.upper), E = Joint(d.fore), H = Joint(d.hand), A = V{d.s * 12, S.y, S.z - 2.f};
        V dir = Norm(H - E), end = H - dir * 1.5f;
        float a = s.arm;
        k.tile = s.sleeve;
        k.Path({A, S, Mix(S, E, 0.5f), Mix(S, E, 0.85f), E + dir * 3.f, Mix(E, end, 0.3f), Mix(E, end, 0.7f), end - dir * 2.f, end},
               {9.5f * a, 10 * a, 8.6f * a, 7.8f * a, 7.6f * a, 7.6f * a, 6.3f * a + s.cuff * 0.5f, 5.6f * a + s.cuff, 5.4f * a + s.cuff}, ArmW, 16);
        if (!s.fingers) continue;
        k.tile = s.hand;
        V knuckle = (Joint(d.finger[2][0]) + Joint(d.finger[3][0])) * 0.5f;
        V m = Mix(H, knuckle, 0.52f);
        k.Ball(m, {Len(knuckle - H) * 0.62f, 7.2f, 3.4f}, On(d.hand), M34(), 16, 8, 2.4f);
        for (int f = 0; f < 5; ++f) {
            int b0 = d.finger[f][0], b1 = d.finger[f][1];
            V p0 = Joint(b0), p1 = Joint(b1), fd = Norm(p1 - p0), tip = p1 + fd * (f == 0 ? 5.f : f == 4 ? 4.5f : 6.5f);
            float r = f == 0 ? 2.5f : f == 4 ? 1.8f : 2.1f;
            float mid = Dot(p1 - p0, fd);
            auto w = [=](V p) { float t = Dot(p - p0, fd); return Chain(t, {{-99, d.hand}, {0, b0}, {mid, b1}}, 1.5f); };
            k.Path({p0 - fd * (f == 0 ? 5.f : 4.f), p0, p1, tip}, {r * 1.1f, r * 1.08f, r, r * 0.78f}, w, 8, 1, {0, 0, 1}, true);
        }
    }
}
static void Legs(Maker& k, const Suit& s, float to = 0.f) {
    k.tile = s.leg;
    for (auto& d : kSide) {
        V T = Joint(d.thigh), C = Joint(d.calf), F = Joint(d.foot), top = V{d.s * 8.5f, T.y, 121};
        float a = s.legs;
        std::vector<V> p = {top, T, Mix(T, C, 0.4f), Mix(T, C, 0.85f), C + (F - C) * 0.08f, Mix(C, F, 0.4f), Mix(C, F, 0.98f - to)};
        k.Path(p, {8.5f * a, 10.8f * a, 9.8f * a, 8.2f * a, 7.9f * a, 7.8f * a, 7.2f * a}, LegW, 16);
    }
}
// Shoes: length forward, height of the shaft, width; round: a big round toe.
static void Shoes(Maker& k, int tile, float len = 27, float shaft = 24, float w = 1, float toe = 1, int sole = -1) {
    for (auto& d : kSide) {
        V F = Joint(d.foot);
        auto wf = [&d](V p) { return Chain(p.z, {{-99, d.foot}, {22, d.calf}}, 6); };
        std::vector<Ring> rs;
        float l[][4] = {{10, 0.5f, 0.5f, 5}, {9, 4.6f, 5, 5}, {3, 6.2f, 6.4f, 6.4f}, {-6, 6.4f, 6.2f, 6.2f}, {-15, 6.8f, 5.2f, 5.2f}, {-22, 6.6f * toe, 4.8f * toe, 4.8f * toe}, {-26, 4.8f * toe, 3.8f * toe, 4.2f * toe}, {-28, 0.5f, 0.5f, 3.6f * toe}};
        for (auto& a : l) rs.push_back({{F.x, F.y + (a[0] < 0 ? a[0] * len / 27 : a[0]), a[3] + 1.2f}, {a[1] * w, 0, 0}, {0, 0, -a[2]}, 2.6f});
        k.tile = tile;
        k.Tube(rs, 16, wf);
        if (shaft > 0) {        // follows the leg, which stands aside in the bind pose
            V C = Joint(d.calf);
            rs.clear();
            for (auto& a : {std::array<float, 4>{5, 6.6f, 7.4f, 1}, {12, 6.8f, 7.4f, 1}, {shaft - 2, 8.4f, 8.6f, 0}, {shaft, 7.8f, 8.f, 0}}) { V c = Mix(F, C, std::max(0.f, a[0] - F.z) / (C.z - F.z)); rs.push_back({{c.x, c.y + a[3], a[0]}, {a[1] * w, 0, 0}, {0, a[2] * std::max(1.f, w), 0}}); }
            k.Tube(rs, 16, wf);
        }
        if (sole >= 0) { k.tile = sole; k.Box({F.x, F.y - (len * 0.98f - 9) * 0.5f, 1.4f}, {6.9f * w, (len + 9) * 0.5f, 1.5f}, wf); }
    }
}
static void Eyes(Maker& k, int white, int pupil, float x, float y, float z, float r, float look = 0) {
    for (float s : {-1.f, 1.f}) {
        k.tile = white; k.Ball({s * x, y, z}, {r, r * 0.8f, r}, On(B_Head), M34(), 14, 8);
        k.tile = pupil; k.Ball({s * x + look, y - r * 0.62f, z - r * 0.05f}, {r * 0.46f, r * 0.3f, r * 0.5f}, On(B_Head), M34(), 10, 6);
    }
}
static void Head(Maker& k, int skin, float w = 1) {
    k.tile = skin;
    k.Stack({{192, 3, 3, -4}, {193.5f, 8 * w, 8.5f, -3.5f}, {198, 12 * w, 12.5f, -1.8f}, {205, 14.2f * w, 15.3f, -0.4f}, {213, 15 * w, 16.4f, 0.6f}, {221, 14.6f * w, 16, 1.2f}, {227, 12 * w, 13.4f, 1.8f}, {231, 7 * w, 8, 2}, {232.5f, 0.02f, 0.02f, 2}}, On(B_Head), 26, 2.15f);
    for (float s : {-1.f, 1.f}) k.Ball({s * 15 * w, 1.5f, 209}, {2.2f, 4, 5.5f}, On(B_Head), Turn({0, 0, 1}, s * 0.35f), 10, 6);
}
static void Belt(Maker& k, const Suit& s, int tile, int buckle, float z = 121) {
    float b = s.belly * std::exp(-(z - 134) * (z - 134) / 420.f);
    k.tile = tile;
    float rx = 17.6f * s.wide + b * 0.62f + 0.9f, ry = 12.5f * s.deep + b * 0.72f + 0.9f, y = 2.8f - b * 0.62f;
    k.Stack({{z - 2.8f, rx - 0.8f, ry - 0.8f, y}, {z - 2.4f, rx, ry, y}, {z + 2.4f, rx, ry, y}, {z + 2.8f, rx - 0.8f, ry - 0.8f, y}}, TorsoW, 28, 2.3f);
    if (buckle >= 0) { k.tile = buckle; k.Box({0, y - ry - 0.2f, z}, {4.4f, 1, 3.4f}, TorsoW); }
}

// ---- 1. the night watchman
static void Watchman(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Quilt, {104, 106, 74}, {}, 1.2f); Paint(m, 1, P_Skin, {205, 158, 132}, {176, 104, 88}); Paint(m, 2, P_Cloth, {58, 56, 62}); Paint(m, 3, P_Fur, {96, 92, 88}, {58, 56, 54}, 0.6f);
    Paint(m, 4, P_Fur, {92, 66, 44}, {52, 36, 24}); Paint(m, 5, P_Fur, {186, 184, 178}, {120, 118, 114}, 0.8f); Paint(m, 6, P_Plain, {238, 234, 222}); Paint(m, 7, P_Plain, {44, 60, 84});
    Paint(m, 8, P_Cloth, {64, 46, 32}); Paint(m, 9, P_Metal, {196, 170, 92}, {150, 116, 50}); Paint(m, 10, P_Knit, {150, 44, 40}, {196, 176, 150}, 1); Paint(m, 11, P_Plain, {120, 52, 48}); Paint(m, 12, P_Cloth, {78, 62, 46});
    Suit s; s.belly = 7; s.wide = 1.08f; s.deep = 1.08f; s.arm = 1.1f; s.cuff = 1.2f; s.hand = 12; s.legs = 1.02f;
    Torso(k, s); Arms(k, s); Legs(k, s); Shoes(k, 3, 25, 46, 1.12f, 1.12f, 8); Belt(k, s, 8, 9, 124);
    // the jacket goes below the belt
    k.tile = 0; k.Stack({{122, 20, 16, 0.6f}, {112, 21.5f, 16.5f, 1.2f}, {101, 23.5f, 17, 2}, {99, 22.5f, 16, 2}}, SkirtW, 28, 2.3f);
    Neck(k, 1);
    k.tile = 10; k.Torus({0, 1.5f, 186}, {11.5f, 0, 0}, {0, 10.5f, 1.f}, 4.2f, TorsoW, 24, 10);
    k.Path({{6, -9, 185}, {8, -13.5f, 174}, {8.5f, -15.5f, 160}, {9, -16.5f, 150}}, {3.4f, 4, 4.2f, 4.2f}, TorsoW, 10, 0.4f);
    Head(k, 1, 1.04f);
    auto head = On(B_Head);
    k.tile = 11; k.Ball({0, -17.6f, 207}, {4, 4.4f, 3.8f}, head);                                             // nose
    Eyes(k, 6, 7, 5.8f, -13.6f, 214, 2.9f);
    k.tile = 1; for (float d : {-1.f, 1.f}) k.Ball({d * 5.8f, -13.4f, 216}, {3.6f, 3.2f, 2.3f}, head, Turn({0, 1, 0}, d * 0.22f), 12, 6);   // heavy lids
    k.tile = 5;                                                                                                  // moustache, brows, stubble
    for (float d : {-1.f, 1.f}) {
        k.Path({{d * 0.6f, -18.2f, 202.5f}, {d * 5, -17.8f, 201.8f}, {d * 10, -14, 198.5f}, {d * 14, -10, 193}}, {3, 3.5f, 2.6f, 0.6f}, head, 10, 0.75f, {0, 1, 0}, true);
        k.Path({{d * 2, -16.6f, 219.4f}, {d * 6.5f, -16.4f, 221}, {d * 11, -12.6f, 218.6f}}, {1.6f, 2, 1.2f}, head, 8, 1, {0, 1, 0}, true);
    }
    k.tile = 4;                                                                                                  // the hat with ear flaps
    k.Stack({{217, 17, 17.6f, 1.6f}, {219, 18.6f, 19.6f, 1.4f}, {227, 18.8f, 19.8f, 1.4f}, {229, 17, 17.8f, 1.6f}}, head, 26);
    k.Box({0, -18.4f, 225.5f}, {12.5f, 2.4f, 6}, head, Turn({1, 0, 0}, 0.10f), 0.5f);
    for (float d : {-1.f, 1.f}) k.Path({{d * 17.6f, 2, 224}, {d * 19, 1.4f, 214}, {d * 18.4f, 0.6f, 203}, {d * 17.4f, 0.4f, 197}}, {7.6f, 7.2f, 6, 3.6f}, head, 14, 0.36f, {1, 0, 0}, true);
    k.tile = 8; k.Stack({{227, 17.2f, 18, 1.6f}, {234, 16.2f, 17, 2}, {239, 11, 12, 2.4f}, {241, 0.02f, 0.02f, 2.4f}}, head, 26);
    k.tile = 9; k.Ball({0, -21, 226}, {2.6f, 0.9f, 2.6f}, head, Turn({1, 0, 0}, 0.10f));
    // a ring of keys on the belt
    k.Torus({-17.5f, -8.6f, 114}, {0, 1, 5}, {2, 3.6f, 0}, 0.7f, SkirtW, 18, 6);
    for (float a : {-0.5f, 0.f, 0.45f}) k.Box({-18 + a * 3, -9.5f + a * 5, 104}, {0.7f, 1.6f, 5.4f}, SkirtW, Turn({1, 0, 0}, a * 0.5f));
}

// ---- 2. the cook
static void Cook(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Buttons, {214, 210, 200}, {60, 56, 56}); Paint(m, 1, P_Skin, {214, 160, 130}, {190, 98, 84}); Paint(m, 2, P_Check, {216, 212, 204}, {52, 56, 66}, 1); Paint(m, 3, P_Plain, {38, 36, 38});
    Paint(m, 4, P_Cloth, {222, 218, 210}); Paint(m, 5, P_Fur, {48, 34, 28}, {24, 18, 16}, 0.8f); Paint(m, 6, P_Plain, {240, 236, 226}); Paint(m, 7, P_Plain, {52, 40, 30}); Paint(m, 8, P_Cloth, {176, 40, 40});
    Paint(m, 9, P_Plain, {206, 110, 96}); Paint(m, 10, P_StripesV, {226, 222, 214}, {206, 202, 194}, 2); Paint(m, 11, P_Plain, {96, 26, 28}); Paint(m, 12, P_Metal, {186, 188, 190}, {150, 150, 154}); Paint(m, 13, P_Cloth, {110, 74, 46});
    Suit s; s.belly = 19; s.wide = 1.12f; s.deep = 1.1f; s.arm = 1.22f; s.legs = 1.1f; s.cuff = 0.8f;
    Torso(k, s); Arms(k, s); Legs(k, s); Shoes(k, 3, 25, 14, 1.1f, 1.15f, 13);
    // apron: the front half of a skirt and the belly
    k.tile = 4; k.Stack({{123, 30, 27, -6}, {110, 28, 24, -4}, {88, 29.5f, 23, -3}, {70, 33, 22, -2}, {68, 32, 21, -2}}, SkirtW, 28, 2.2f);
    k.tile = 8; k.Torus({0, 1.6f, 185}, {11, 0, 0}, {0, 10, 1.4f}, 3, TorsoW, 22, 8);
    for (float d : {-1.f, 1.f}) k.Path({{0, -11.5f, 183}, {d * 4.5f, -14.5f, 177}, {d * 6, -15.5f, 171}}, {2, 3, 0.8f}, TorsoW, 8, 0.5f);
    Neck(k, 1, 8.5f);
    Head(k, 1, 1.12f);
    auto head = On(B_Head);
    k.tile = 1; k.Ball({0, -4.5f, 195.5f}, {13, 11, 7}, head);                                                   // the second chin
    k.tile = 9; k.Ball({0, -18, 207.5f}, {4.4f, 5, 4.2f}, head);
    for (float d : {-1.f, 1.f}) k.Ball({d * 9.6f, -11.6f, 205}, {4.4f, 3.6f, 3.8f}, head);
    Eyes(k, 6, 7, 6, -13.8f, 215, 2.6f);
    k.tile = 5;
    for (float d : {-1.f, 1.f}) {                                                                                 // curled moustache
        k.Path({{d * 0.5f, -19, 202.6f}, {d * 5, -18.4f, 201}, {d * 10.5f, -15.5f, 201}, {d * 15, -12.6f, 204.5f}, {d * 15.4f, -12.4f, 208.6f}, {d * 12.6f, -14.4f, 209.4f}}, {2.4f, 2.8f, 2.1f, 1.4f, 1, 0.6f}, head, 8, 1, {0, 1, 0}, true);
        k.Path({{d * 2.6f, -16.8f, 220.6f}, {d * 6.6f, -16.4f, 222.6f}, {d * 10.6f, -13, 221.4f}}, {1.4f, 1.9f, 0.9f}, head, 8, 1, {0, 1, 0}, true);
    }
    k.tile = 11; k.Ball({0, -14.6f, 197.6f}, {4.6f, 2.2f, 1.7f}, head);
    k.tile = 10;                                                                                                  // the tall hat
    k.Stack({{221, 16, 17, 1.4f}, {222, 17, 18, 1.4f}, {236, 16.4f, 17.4f, 2}, {237, 15.6f, 16.6f, 2}}, head, 28);
    k.tile = 4;
    for (int i = 0; i < 7; ++i) { float a = i * 2 * kPi / 7; k.Ball({std::cos(a) * 11, 2.4f + std::sin(a) * 11, 245 + 1.6f * std::sin(i * 2.3f)}, {9.6f, 9.6f, 10}, head, M34(), 14, 8); }
    k.Ball({0, 2.4f, 250}, {12.5f, 12.5f, 9}, head);
    // a ladle at the waist
    k.tile = 12; k.Path({{31, -7, 124}, {32.5f, -8, 108}, {33, -9, 96}}, {1, 1, 1.1f}, SkirtW, 8); k.Ball({33, -9.4f, 92}, {5, 5, 4}, SkirtW);
}

// ---- 3. the clown
static void Clown(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Dots, {186, 172, 60}, {150, 46, 70}, 1); Paint(m, 1, P_Skin, {226, 222, 214}, {190, 184, 180}); Paint(m, 2, P_StripesV, {58, 112, 128}, {186, 172, 60}, 1); Paint(m, 3, P_Plain, {170, 40, 44});
    Paint(m, 4, P_Fur, {40, 148, 118}, {20, 84, 78}, 0.6f); Paint(m, 5, P_Plain, {206, 34, 40}); Paint(m, 6, P_Plain, {240, 236, 214}); Paint(m, 7, P_Plain, {20, 18, 22}); Paint(m, 8, P_StripesV, {214, 208, 200}, {150, 46, 70}, 2);
    Paint(m, 9, P_Plain, {226, 208, 150}); Paint(m, 10, P_Cloth, {220, 216, 210}); Paint(m, 11, P_Plain, {48, 84, 150}); Paint(m, 12, P_Dots, {58, 112, 128}, {186, 172, 60}, 0.8f);
    Suit s; s.belly = 9; s.wide = 1.12f; s.deep = 1.12f; s.arm = 1.2f; s.legs = 1.25f; s.cuff = 2.6f; s.hand = 10; s.sleeve = 12;
    Torso(k, s); Arms(k, s); Legs(k, s); Shoes(k, 3, 44, 14, 1.35f, 1.7f, 7);
    k.tile = 8;                                                                                                   // the ruff and cuffs
    k.Torus({0, 1.8f, 185.5f}, {16, 0, 0}, {0, 15, 0}, 5, TorsoW, 60, 8, 1.4f, 10);
    for (auto& d : kSide) { V H = Joint(d.hand); k.Torus(H + V{d.s * -3, 0, 0}, {0, 8.6f, 0}, {0, 0, 8.6f}, 2.6f, On(d.fore), 40, 6, 1.2f, 8); V F = Joint(d.foot); k.Torus({F.x - d.s * 1.4f, F.y, 20}, {10.6f, 0, 0}, {0, 10.6f, 0}, 2.6f, On(d.calf), 40, 6, 1.2f, 8); }
    k.tile = 5; for (float z : {168.f, 152.f, 136.f}) k.Ball({0, z > 160 ? -13.4f : z > 140 ? -16.f : -20.4f, z}, {4, 3.4f, 4}, TorsoW, M34(), 14, 8);
    Neck(k, 1);
    Head(k, 1, 1.02f);
    auto head = On(B_Head);
    k.tile = 11; for (float d : {-1.f, 1.f}) k.Ball({d * 6, -11.6f, 216.4f}, {4.4f, 4, 6.8f}, head, M34(), 14, 8);
    Eyes(k, 6, 7, 6, -14.6f, 213.6f, 3.1f);
    k.tile = 5; k.Ball({0, -19.4f, 207}, {4.9f, 4.9f, 4.9f}, head);
    k.Path({{-12, -9.6f, 206.5f}, {-8.6f, -13.6f, 200}, {0, -15.6f, 197}, {8.6f, -13.6f, 200}, {12, -9.6f, 206.5f}}, {0.8f, 2.6f, 3.4f, 2.6f, 0.8f}, head, 10, 0.7f, {0, 1, 0}, true);       // the grin
    k.tile = 7; k.Path({{-9.6f, -13.6f, 203.4f}, {-6, -15.6f, 199.8f}, {0, -17.2f, 198}, {6, -15.6f, 199.8f}, {9.6f, -13.6f, 203.4f}}, {0.4f, 1.5f, 2.1f, 1.5f, 0.4f}, head, 10, 0.7f, {0, 1, 0}, true);
    k.tile = 9; for (int i = -3; i <= 3; ++i) { float x = i * 2.1f; k.Box({x, -18.2f + 0.06f * x * x, 199 + 0.075f * x * x}, {0.95f, 0.5f, 1.3f}, head); }
    k.tile = 7; for (float d : {-1.f, 1.f}) k.Path({{d * 2.6f, -15, 223}, {d * 6.4f, -14.6f, 227}, {d * 10, -10.8f, 224.6f}}, {0.6f, 1.1f, 0.5f}, head, 6, 1, {0, 1, 0}, true);
    k.tile = 4;                                                                                                   // hair
    for (float d : {-1.f, 1.f}) for (auto& h : {std::array<float, 5>{17, 4, 216, 8.6f, 0}, {21, 3, 223, 7.6f, 0}, {19, 6, 208, 6.6f, 0}, {15.5f, 7.5f, 225, 8, 0}, {25, 4, 215.5f, 5.6f, 0}}) k.Ball({d * h[0], h[1], h[2]}, {h[3], h[3], h[3]}, head, M34(), 12, 8);
    k.tile = 2;                                                                                                   // a little cap askew
    M34 tilt = Turn({0, 1, 0}, 0.28f);
    k.Path({V{4, 1, 230}, V{7, 1, 239}, V{10.5f, 1, 249}}, {9.4f, 6, 0.4f}, head, 18);
    k.tile = 5; k.Ball({11, 1, 250.5f}, {3.2f, 3.2f, 3.2f}, head, tilt, 12, 8);
}

// ---- 4. the plague doctor
static void Doctor(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Cloth, {46, 42, 44}); Paint(m, 1, P_Cloth, {92, 62, 40}); Paint(m, 2, P_Cloth, {40, 36, 38}); Paint(m, 3, P_Plain, {34, 28, 26});
    Paint(m, 4, P_Skin, {150, 122, 88}, {96, 72, 50}); Paint(m, 5, P_Metal, {176, 138, 74}, {110, 78, 40}); Paint(m, 6, P_Glow, {150, 40, 34}); Paint(m, 7, P_Cloth, {30, 28, 30}); Paint(m, 8, P_Plain, {70, 50, 34}); Paint(m, 9, P_Glow, {120, 176, 96}); Paint(m, 10, P_StripesV, {52, 48, 50}, {38, 34, 36}, 2);
    Suit s; s.wide = 0.98f; s.cuff = 2.6f; s.legs = 0.9f;
    Torso(k, s); Arms(k, s); Legs(k, s); Shoes(k, 3, 27, 20, 1, 1, 7);
    k.tile = 10; k.Stack({{124, 18, 13.4f, 2.8f}, {112, 21, 16, 2.8f}, {92, 27, 19, 3}, {66, 36, 23, 3}, {40, 45, 27, 3}, {24, 50, 30, 3}, {23, 48, 28, 3}}, SkirtW, 40, 2.3f);
    Belt(k, s, 8, 5, 123);
    k.tile = 0; k.Stack({{158, 32, 18, 3}, {166, 28.5f, 17, 3}, {176, 22, 14.4f, 3}, {185, 13, 11, 3}, {191, 11, 11, 2}, {193, 10, 10, 2}}, TorsoW, 32, 2.2f);      // the cape
    Neck(k, 2, 9);
    auto head = On(B_Head);
    k.tile = 4;                                                                                                   // the leather mask with the beak
    k.Stack({{191, 8, 8, -1}, {197, 13, 13, 0}, {207, 15, 16, 0.6f}, {217, 15, 16.4f, 1}, {226, 12, 13, 1.6f}, {231, 0.02f, 0.02f, 2}}, head, 26);
    k.Path({{0, -8, 208}, {0, -17, 207.4f}, {0, -27, 204.6f}, {0, -36, 199.6f}, {0, -43, 193}}, {10, 7.4f, 5, 2.9f, 0.5f}, head, 16, 0.9f, {0, 0, 1});
    k.tile = 8; for (float y : {-15.5f, -22.f}) k.Torus({0, y, y > -20 ? 207.6f : 206}, {y > -20 ? 8.f : 6.4f, 0, 0}, {0, 0.6f, y > -20 ? 7.4f : 6.f}, 0.7f, head, 20, 6);
    k.tile = 5; for (float d : {-1.f, 1.f}) k.Torus({d * 7, -14.2f, 214.5f}, {4.6f, d * 1.4f, 0}, {0, 0, 4.6f}, 1.3f, head, 20, 8);
    k.tile = 6; for (float d : {-1.f, 1.f}) k.Ball({d * 7, -14, 214.5f}, {4.2f, 1.8f, 4.2f}, head, Turn({0, 0, 1}, d * 0.3f), 14, 8);
    k.tile = 7;                                                                                                   // the hat
    k.Stack({{223, 17, 17.6f, 1.6f}, {223.6f, 33, 32, 1.6f}, {225, 33.4f, 32.4f, 1.6f}, {226, 17, 17.4f, 1.6f}, {229, 15.6f, 16, 1.8f}, {243, 14, 14.4f, 2.4f}, {245, 11, 11.4f, 2.4f}, {245.5f, 0.02f, 0.02f, 2.4f}}, head, 32);
    k.tile = 1; k.Stack({{226.4f, 16.4f, 16.8f, 1.7f}, {227, 17, 17.4f, 1.7f}, {231, 16.4f, 16.8f, 1.8f}, {231.6f, 15, 15.4f, 1.8f}}, head, 28);
    // a lamp and vials on the belt
    k.tile = 5; k.Ball({-19, -9, 118.5f}, {1.8f, 1.8f, 1.8f}, SkirtW); k.Stack({{98, 4.6f, 4.6f, -11}, {99, 5.4f, 5.4f, -11}, {101, 5, 5, -11}}, SkirtW, 14, 2, -22); k.Stack({{111, 5, 5, -11}, {113, 4, 4, -11}, {117, 1, 1, -11}}, SkirtW, 14, 2, -22);
    k.tile = 9; k.Stack({{101, 3.8f, 3.8f, -11}, {106, 4.4f, 4.4f, -11}, {111, 3.6f, 3.6f, -11}}, SkirtW, 14, 2, -22);
    for (float x : {12.f, 17.f}) k.Stack({{109, 1.6f, 1.6f, -14}, {110, 2.1f, 2.1f, -14}, {116, 2.1f, 2.1f, -14}, {118, 1, 1, -14}}, SkirtW, 10, 2, x);
}

// ---- 5. the pumpkin scarecrow
static void Scarecrow(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Plaid, {150, 48, 40}, {44, 34, 40}, 1.2f); Paint(m, 1, P_Straw, {190, 156, 84}, {130, 98, 46}); Paint(m, 2, P_Cloth, {66, 78, 104}); Paint(m, 3, P_Cloth, {74, 52, 36});
    Paint(m, 4, P_Pumpkin, {206, 110, 34}, {158, 70, 22}); Paint(m, 5, P_Glow, {248, 196, 70}); Paint(m, 6, P_Plain, {42, 22, 12}); Paint(m, 7, P_Cloth, {84, 66, 48}); Paint(m, 8, P_Plaid, {90, 120, 70}, {50, 60, 44}, 1.6f); Paint(m, 9, P_Plain, {84, 98, 46}); Paint(m, 10, P_Straw, {150, 116, 70}, {100, 74, 40});
    Suit s; s.wide = 0.95f; s.arm = 1.05f; s.cuff = 2; s.legs = 0.98f; s.hand = 1;
    Torso(k, s); Arms(k, s); Legs(k, s, 0.12f); Shoes(k, 3, 28, 16, 1.05f, 1.1f, 6);
    k.tile = 0; k.Stack({{121, 18, 13.4f, 2.8f}, {112, 19.6f, 14.6f, 2.8f}, {103, 21, 15.6f, 2.8f}, {102, 19.4f, 14, 2.8f}}, SkirtW, 28, 2.3f);
    k.tile = 10; k.Torus({0, 2.8f, 121}, {18.2f, 0, 0}, {0, 13.6f, 0}, 1.5f, TorsoW, 28, 8); for (float d : {-1.f, 1.f}) k.Path({{0, -11.6f, 121}, {d * 3, -13.4f, 113}, {d * 4.4f, -14.6f, 103}}, {1.4f, 1.2f, 1.5f}, SkirtW, 8);
    auto tuft = [&](V c, V dir, float r, float len, int n, const WF& w) {                                         // straw sticking out
        V a = Norm(Cross(dir, std::fabs(dir.z) > 0.8f ? V{0, 1, 0} : V{0, 0, 1})), b = Cross(dir, a);
        k.tile = 1;
        for (int i = 0; i < n; ++i) {
            float t = i * 2 * kPi / n, q = 0.75f + 0.5f * Rnd(i, n, 5);
            V o = a * std::cos(t) + b * std::sin(t);
            k.Path({c + o * (r * 0.7f), c + o * r + dir * (len * 0.5f * q), c + o * (r * 1.35f) + dir * (len * q)}, {1.5f, 1.2f, 0.2f}, w, 5);
        }
    };
    for (auto& d : kSide) { V H = Joint(d.hand); tuft(H + V{d.s * -2, 0, 0}, {d.s * 1.f, 0, 0}, 6.4f, 9, 11, On(d.hand)); V F = Joint(d.foot); tuft({F.x - d.s * 0.8f, F.y, 20}, {0, 0, -1}, 7.4f, 7, 11, On(d.calf)); }
    tuft({0, 2.4f, 184}, {0, 0, -1}, 11, 13, 16, TorsoW); tuft({0, 2.4f, 184}, {0, 0, 1}, 9, 8, 12, TorsoW);
    Neck(k, 1, 6);
    k.tile = 8; k.Box({-9.5f, -10.4f, 160}, {5, 0.6f, 5.6f}, TorsoW, Turn({0, 1, 0}, 0.15f));
    auto head = On(B_Head);
    // the pumpkin
    k.tile = 4;
    std::vector<Ring> rs;
    for (int i = 0; i <= 12; ++i) { float a = (i / 12.f - 0.5f) * kPi, c = i == 0 || i == 12 ? 0.f : std::pow(std::cos(a), 0.8f); rs.push_back({{0, 0.5f, 211 + 17 * std::sin(a) - 2.5f * std::exp(-std::pow((i - 12) / 2.f, 2.f))}, {21 * c, 0, 0}, {0, 20 * c, 0}}); }
    int v0 = (int)m.v.size();
    k.Tube(rs, 40, head);
    for (size_t i = v0; i < m.v.size(); ++i) { Vert& q = m.v[i]; float a = std::atan2(q.p[0], -(q.p[1] - 0.5f)), g = 1 - 0.07f * std::pow(std::fabs(std::sin(a * 5 + kPi / 2)), 6.f); q.p[0] *= g; q.p[1] = 0.5f + (q.p[1] - 0.5f) * g; }   // ribs
    k.tile = 9; k.Path({{0, 0.5f, 225}, {1, 1, 231}, {4, 0, 236}}, {3.6f, 2.4f, 2.8f}, head, 8);
    auto face = [&](std::vector<V> p, std::vector<float> r) { k.tile = 6; k.Path(p, r, head, 8, 0.5f, {0, 1, 0}, true); for (auto& q : p) q.y -= 0.9f; for (auto& q : r) q *= 0.68f; k.tile = 5; k.Path(p, r, head, 8, 0.5f, {0, 1, 0}, true); };
    for (float d : {-1.f, 1.f}) face({{d * 5, -18.4f, 213}, {d * 8.4f, -17.4f, 215.4f}, {d * 12, -15, 218.8f}}, {2.2f, 3.4f, 1.2f});
    face({{0, -19.6f, 206}, {0, -19.8f, 209}}, {1.9f, 1.1f});
    face({{-13, -13.6f, 206}, {-9.5f, -16.4f, 201.4f}, {-6.6f, -17.8f, 203}, {-3.4f, -17.8f, 199.4f}, {0, -18.6f, 201.4f}, {3.4f, -17.8f, 199.4f}, {6.6f, -17.8f, 203}, {9.5f, -16.4f, 201.4f}, {13, -13.6f, 206}}, {0.9f, 1.7f, 1.7f, 1.8f, 1.8f, 1.8f, 1.7f, 1.7f, 0.9f});
    k.tile = 7;                                                                                                   // the old hat
    k.Stack({{226, 14, 14, 1.4f}, {225, 27, 26, 1.4f}, {226.4f, 27.6f, 26.6f, 1.4f}, {229, 15, 15, 1.6f}, {238, 12, 12, 2.6f}, {248, 7, 7, 5.6f}, {254, 3.4f, 3.4f, 10}, {256, 0.02f, 0.02f, 13}}, head, 28);
    k.tile = 10; k.Torus({0, 1.8f, 230.4f}, {14.8f, 0, 0}, {0, 14.8f, 0}, 1.3f, head, 26, 6);
    k.tile = 8; k.Box({6, -9, 241}, {3.6f, 0.7f, 3.6f}, head, Turn({1, 0, 0}, -0.45f) * Turn({0, 1, 0}, 0.3f));
}

// ---- 6. the patched toy bear
static void Bear(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Fur, {134, 92, 58}, {92, 58, 34}, 0.7f); Paint(m, 1, P_Fur, {190, 154, 108}, {150, 112, 72}, 0.7f); Paint(m, 2, P_Plain, {22, 18, 18}); Paint(m, 3, P_Plaid, {70, 96, 130}, {40, 52, 78}, 1.6f);
    Paint(m, 4, P_Dots, {150, 40, 52}, {220, 206, 190}, 1.2f); Paint(m, 5, P_Plain, {196, 180, 150}); Paint(m, 6, P_Fur, {112, 62, 58}, {80, 40, 40}, 0.7f); Paint(m, 7, P_Plain, {84, 22, 26}); Paint(m, 8, P_Check, {170, 140, 60}, {120, 84, 40}, 0.8f);
    Suit s; s.torso = 0; s.sleeve = 0; s.leg = 0; s.belly = 15; s.wide = 1.14f; s.deep = 1.12f; s.arm = 1.36f; s.legs = 1.36f; s.fingers = false;
    Torso(k, s); Arms(k, s); Legs(k, s);
    k.tile = 1; k.Ball({0, -18.6f, 136}, {19, 13.6f, 23}, TorsoW, M34(), 24, 14);
    for (auto& d : kSide) {
        V H = Joint(d.hand), F = Joint(d.foot);
        k.tile = 0; k.Ball(H + V{d.s * 7, -0.5f, 0}, {12.5f, 11, 10}, On(d.hand));
        k.tile = 1; k.Ball(H + V{d.s * 9.5f, -0.5f, -6.6f}, {7.4f, 6.6f, 4.2f}, On(d.hand));
        k.tile = 0; k.Ball({F.x, F.y - 9, 9.6f}, {12.6f, 20, 9.6f}, On(d.foot), M34(), 20, 10, 2.3f);
        k.tile = 1; k.Ball({F.x, F.y - 25.4f, 10.6f}, {9, 5, 7.4f}, On(d.foot));
    }
    k.tile = 3; k.Box({-14.5f, -10.6f, 168}, {6.4f, 1, 6}, TorsoW, Turn({0, 0, 1}, -0.55f));
    k.tile = 8; k.Box({24.5f, -7.4f, 113}, {1, 6, 6.6f}, LegW, Turn({0, 0, 1}, -0.45f));
    k.tile = 5;                                                                                                   // seams
    for (int i = 0; i < 7; ++i) k.Box({0, -32.f + 0.34f * (i - 2.6f) * (i - 2.6f), 125 + i * 4.4f}, {2.4f, 0.8f, 0.5f}, TorsoW);
    Neck(k, 0, 10);
    auto head = On(B_Head);
    k.tile = 0; k.Ball({0, 0, 213}, {22, 20, 20.5f}, head, M34(), 28, 16);
    for (float d : {-1.f, 1.f}) { k.tile = 0; k.Ball({d * 17.5f, 3, 230}, {8.6f, 4.8f, 8.6f}, head, Turn({0, 0, 1}, d * 0.25f)); k.tile = 6; k.Ball({d * 17.4f, -0.2f, 230}, {5.6f, 2.8f, 5.6f}, head, Turn({0, 0, 1}, d * 0.25f)); }
    k.tile = 1; k.Ball({0, -17, 206}, {11, 9.6f, 8.4f}, head, M34(), 20, 12);
    k.tile = 2; k.Ball({0, -26, 210}, {4.4f, 2.8f, 3.2f}, head);
    k.Path({{0, -26.6f, 206.6f}, {0, -26.3f, 203}}, {0.6f, 0.6f}, head, 6); k.Path({{-6, -23, 203}, {-3, -25.2f, 200.6f}, {0, -25.9f, 202.6f}, {3, -25.2f, 200.6f}, {6, -23, 203}}, {0.5f, 0.7f, 0.7f, 0.7f, 0.5f}, head, 6, 1, {0, 1, 0}, true);
    k.Ball({-8.4f, -17.8f, 218}, {4, 2, 4}, head, Turn({0, 0, 1}, -0.35f)); k.tile = 5; k.Torus({-8.8f, -19.4f, 218}, {2.6f, 0.9f, 0}, {0, 0, 2.6f}, 0.5f, head, 16, 6);           // a button eye
    for (float a : {0.78f, -0.78f}) { k.tile = 2; k.Box({8.4f, -18.6f, 218}, {5, 1, 1}, head, Turn({0, 0, 1}, 0.38f) * Turn({0, 1, 0}, a)); }                                        // and a lost one
    k.tile = 3; k.Box({11, -8.8f, 229}, {5, 0.8f, 4.4f}, head, Turn({0, 0, 1}, 0.4f) * Turn({1, 0, 0}, -0.85f));
    k.tile = 4;                                                                                                   // the bow tie
    for (float d : {-1.f, 1.f}) k.Path({{d * 1, -16.4f, 187}, {d * 8, -17.4f, 187.6f}, {d * 14, -16, 188}}, {2.4f, 5.4f, 7}, TorsoW, 12, 0.45f);
    k.Ball({0, -17.4f, 187}, {3.2f, 2.8f, 3.4f}, TorsoW);
}

// ---- 7. the rusty robot
static void Robot(Model& m) {
    Maker k(m);
    Paint(m, 0, P_Metal, {112, 134, 132}, {146, 84, 46}); Paint(m, 1, P_Metal, {86, 90, 96}, {110, 70, 44}); Paint(m, 2, P_StripesH, {58, 60, 66}, {34, 36, 40}, 2.4f); Paint(m, 3, P_Metal, {150, 72, 52}, {90, 48, 34});
    Paint(m, 4, P_Glow, {255, 176, 60}); Paint(m, 5, P_Plain, {24, 26, 30}); Paint(m, 6, P_Glow, {190, 52, 44}); Paint(m, 7, P_Glow, {80, 170, 110}); Paint(m, 8, P_StripesV, {30, 32, 36}, {176, 170, 150}, 1); Paint(m, 9, P_Plain, {206, 200, 184});
    k.tile = 0;
    k.Stack({{122, 18, 13, 2.8f}, {124, 21, 15.5f, 2.8f}, {150, 24, 17, 2.8f}, {174, 25, 17, 2.8f}, {178, 22, 14.5f, 2.8f}}, TorsoW, 36, 7);
    k.tile = 1; k.Stack({{104, 13, 10, 2.8f}, {106, 16, 12, 2.8f}, {117, 16, 12, 2.8f}, {119, 14, 10, 2.8f}}, On(B_Spine), 30, 5);
    k.tile = 2; k.Stack({{116, 12, 9, 2.8f}, {125, 12, 9, 2.8f}}, TorsoW, 20); k.Stack({{176, 8, 8, 2.6f}, {198, 8, 8, 1.6f}}, TorsoW, 18);
    k.tile = 5; k.Box({0, -14, 159}, {13, 1, 8.6f}, TorsoW);                                                    // the panel on the chest
    k.tile = 9; k.Ball({-6.4f, -15, 161}, {4.8f, 1, 4.8f}, TorsoW); k.tile = 6; k.Box({-5.6f, -16.2f, 162.2f}, {0.45f, 0.4f, 3.4f}, TorsoW, Turn({0, 1, 0}, 0.7f));
    k.tile = 6; k.Ball({3.6f, -15.2f, 163.6f}, {1.7f, 1.2f, 1.7f}, TorsoW); k.tile = 7; k.Ball({8.6f, -15.2f, 163.6f}, {1.7f, 1.2f, 1.7f}, TorsoW); k.tile = 4; k.Ball({6.1f, -15.2f, 158}, {1.7f, 1.2f, 1.7f}, TorsoW);
    k.tile = 3; k.Box({0, -14.2f, 137}, {11.5f, 0.8f, 6.4f}, TorsoW); k.tile = 5; for (float z : {133.6f, 136.f, 138.4f, 140.8f}) k.Box({0, -15.2f, z}, {9, 0.4f, 0.6f}, TorsoW);
    for (auto& d : kSide) {
        V S = Joint(d.upper), E = Joint(d.fore), H = Joint(d.hand), T = Joint(d.thigh), C = Joint(d.calf), F = Joint(d.foot), dir = Norm(H - E);
        k.tile = 3; k.Ball({d.s * 27, S.y, S.z - 4}, {9.6f, 10.6f, 10.6f}, [&](V) { return W().Add(d.clav, 0.35f).Add(d.upper, 0.65f); }, M34(), 20, 12);
        k.tile = 2; k.Path({V{d.s * 30, S.y, S.z}, Mix(S, E, 0.6f), E, E + dir * 8.f}, {5, 5, 5, 5}, ArmW, 14);
        k.tile = 1; k.Ball(E, {6.6f, 6.6f, 6.6f}, On(d.fore), M34(), 14, 8);
        k.tile = 0; { std::vector<Ring> rs; for (auto& a : {std::pair<float, float>{0.12f, 5.5f}, {0.16f, 7.4f}, {0.8f, 9.6f}, {0.86f, 9.4f}, {0.88f, 6}}) rs.push_back({Mix(E, H, a.first), {0, a.second, 0}, {0, 0, a.second}, 5}); k.Tube(rs, 24, On(d.fore)); }
        k.tile = 2; k.Path({Mix(E, H, 0.84f), H + dir * 2.f}, {5, 5}, [&d](V p) { return Chain(std::fabs(p.x), {{-99, d.fore}, {101, d.hand}}, 3); }, 14);
        k.tile = 1; k.Ball(H + dir * 4.f, {5.4f, 7, 6}, On(d.hand), M34(), 16, 8);
        k.tile = 3;                                                                                                  // three claws, moved by the finger bones
        for (auto& c : {std::array<float, 3>{0, -5.4f, -1}, {2, -1.4f, 3.6f}, {4, 4.6f, -1}}) {
            const int* fb = d.finger[(int)c[0]]; V b = H + V{d.s * 7, c[1], c[2]}, mid = b + V{d.s * 7, c[1] * 0.45f, c[2] * 0.4f}, tip = b + V{d.s * 14, c[1] * 0.05f, c[2] * 0.1f - 2};
            float mx = std::fabs(mid.x); int h = d.hand, f0 = fb[0], f1 = fb[1];
            k.Path({b, mid, tip}, {2.6f, 2.3f, 0.9f}, [=](V p) { return Chain(std::fabs(p.x), {{-99, h}, {std::fabs(b.x) + 1, f0}, {mx, f1}}, 1.5f); }, 8, 1, {0, 1, 0}, true);
        }
        k.tile = 2; k.Path({{d.s * 9.5f, 2.8f, 112}, T, Mix(T, C, 0.5f), C, Mix(C, F, 0.3f)}, {6, 6, 6, 6, 6}, LegW, 14);
        k.tile = 1; k.Ball(C, {8, 8, 8}, On(d.calf), M34(), 16, 10);
        k.tile = 0; { std::vector<Ring> rs; for (auto& a : {std::pair<float, float>{0.16f, 6}, {0.2f, 8.4f}, {0.86f, 11}, {0.93f, 10.6f}}) rs.push_back({Mix(C, F, a.first), {a.second, 0, 0}, {0, a.second, 0}, 5}); k.Tube(rs, 24, On(d.calf)); }
        k.tile = 3; { std::vector<Ring> rs; for (auto& a : {std::array<float, 3>{0, 11.5f, 0}, {1, 12.5f, 0}, {6, 12, 1}, {11, 9.6f, 3}, {14, 7, 5}}) rs.push_back({{F.x, F.y - 9 + a[2], a[0]}, {a[1], 0, 0}, {0, a[1] * 1.7f - a[2], 0}, 5}); k.Tube(rs, 26, On(d.foot)); }
    }
    auto head = On(B_Head);
    k.tile = 0; k.Stack({{195, 15, 13.6f, 0.5f}, {197, 17.6f, 16, 0.5f}, {222, 17.6f, 16, 0.5f}, {225, 15, 13.6f, 0.5f}}, head, 36, 6);
    k.tile = 1; k.Stack({{224, 11, 10, 0.5f}, {228, 9, 8, 0.5f}, {229.6f, 4, 4, 0.5f}}, head, 20);
    for (float d : {-1.f, 1.f}) { k.tile = 3; k.Path({{d * 16, 0.5f, 210}, {d * 21, 0.5f, 210}}, {5.6f, 4.6f}, head, 16); k.tile = 1; k.Torus({d * 7.4f, -15.8f, 213.4f}, {5.4f, 0, 0}, {0, 0, 5.4f}, 1.5f, head, 22, 8); k.tile = 4; k.Ball({d * 7.4f, -15.2f, 213.4f}, {4.6f, 2.2f, 4.6f}, head, M34(), 16, 8); }
    k.tile = 5; k.Box({0, -15.6f, 202}, {10.6f, 0.9f, 3.4f}, head); k.tile = 8; k.Box({0, -16.4f, 202}, {9.6f, 0.5f, 2.6f}, head);
    k.tile = 1; k.Path({{0, 0.5f, 228}, {0, 0.5f, 240}, {2.4f, 0.5f, 247}}, {1, 0.8f, 0.8f}, head, 8); k.tile = 6; k.Ball({2.8f, 0.5f, 249}, {3, 3, 3}, head);
}

// ---- 8. the guest from space
static void Alien(Model& m) {
    Maker k(m);
    Paint(m, 0, P_StripesH, {92, 98, 124}, {78, 84, 108}, 1.6f); Paint(m, 1, P_Skin, {128, 150, 118}, {84, 108, 92}); Paint(m, 2, P_Plain, {70, 74, 98}); Paint(m, 3, P_Plain, {48, 50, 66});
    Paint(m, 4, P_Plain, {12, 12, 18}); Paint(m, 5, P_Glow, {210, 230, 255}); Paint(m, 6, P_Glow, {90, 200, 220}); Paint(m, 7, P_Metal, {170, 172, 184}, {120, 124, 140}); Paint(m, 8, P_Plain, {62, 40, 56});
    Suit s; s.wide = 0.76f; s.deep = 0.82f; s.arm = 0.74f; s.legs = 0.76f; s.hand = 1; s.torso = 0; s.sleeve = 2; s.leg = 2;
    Torso(k, s); Arms(k, s); Legs(k, s); Shoes(k, 3, 25, 34, 0.9f, 1, 7);
    Belt(k, s, 7, 6, 122);
    k.tile = 7; k.Torus({0, 2.6f, 183.5f}, {9.6f, 0, 0}, {0, 9, 0}, 1.8f, TorsoW, 24, 8);
    for (auto& d : kSide) { k.tile = 7; V S = Joint(d.upper), H = Joint(d.hand); k.Ball({d.s * 20, S.y, S.z - 1}, {7.4f, 8.4f, 7}, [&](V) { return W().Add(d.clav, 0.5f).Add(d.upper, 0.5f); }); k.Torus(H + V{d.s * -4, 0, 0}, {0, 5, 0}, {0, 0, 5}, 1.4f, On(d.fore), 18, 8); }
    k.tile = 7; k.Ball({0, -8.4f, 163}, {6, 2, 6}, TorsoW); k.tile = 6; k.Ball({0, -9.6f, 163}, {4, 1.8f, 4}, TorsoW);
    Neck(k, 1, 4.4f);
    auto head = On(B_Head);
    k.tile = 1;                                                                                                   // a big skull on a thin neck
    k.Stack({{192, 1, 1, -6}, {193.4f, 4.4f, 4.6f, -5}, {198, 8.4f, 9, -3}, {205, 13, 13.4f, -1}, {213, 18.4f, 18, 1.4f}, {222, 21.6f, 21, 3.6f}, {231, 21, 20.6f, 5.4f}, {239, 15.6f, 15.6f, 6.6f}, {243.6f, 7.6f, 7.6f, 7}, {245, 0.02f, 0.02f, 7}}, head, 30);
    for (float d : {-1.f, 1.f}) {
        M34 r = Turn({0, 0, 1}, d * 0.55f) * Turn({0, 1, 0}, d * -0.55f);
        k.tile = 4; k.Ball({d * 8.8f, -11.6f, 211.6f}, {7.6f, 4.4f, 5}, head, r, 20, 12);
        k.tile = 5; k.Ball({d * 8.8f - 2, -16.2f, 214}, {1.1f, 0.7f, 1.1f}, head, M34(), 8, 6);
        k.tile = 1; k.Path({{d * 8, 2, 240}, {d * 11, -1, 250}, {d * 13, -6, 257}}, {1.7f, 1.1f, 0.9f}, head, 8); k.tile = 6; k.Ball({d * 13.2f, -6.6f, 258.6f}, {2.6f, 2.6f, 2.6f}, head, M34(), 12, 8);
        k.tile = 8; k.Ball({d * 1.5f, -12.8f, 204}, {0.6f, 0.7f, 1.1f}, head, M34(), 8, 6);
    }
    k.tile = 8; k.Ball({0, -10.6f, 198.6f}, {3.2f, 1.6f, 0.7f}, head);
}

struct Character { const char *key, *name, *desc; void (*build)(Model&); };
static const Character kChars[] = {
    {"watchman", "Сторож Матвеич", "Ватник, ушанка, валенки и связка ключей на поясе", Watchman},
    {"cook", "Повар Жора", "Высокий колпак, закрученные усы и поварёшка", Cook},
    {"clown", "Клоун Хлоп", "Костюм в горошек, длинные ботинки, слишком широкая улыбка", Clown},
    {"doctor", "Чумной доктор", "Длинный плащ, маска с клювом и лампа", Doctor},
    {"pumpkin", "Тыквенник", "Огородное пугало со светящейся тыквой вместо головы", Scarecrow},
    {"bear", "Плюш", "Старый плюшевый медведь: заплатки и один глаз-пуговица", Bear},
    {"robot", "Робот РЖ-7", "Ржавый корпус, клешни и лампочки", Robot},
    {"alien", "Гость", "Худой пришелец с большой головой", Alien},
};
static const int kCharCount = (int)std::size(kChars);

void BuildCharacter(int i, Model& out) {
    out = Model();
    if (i < 0 || i >= kCharCount) return;
    out.key = kChars[i].key;
    out.name = kChars[i].name;
    kChars[i].build(out);
}
