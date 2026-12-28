// ZenClient - the list of game modes: rules shared by the game side (features_pvp.inl) and the menu (ui_pvp.inl).
#pragma once

enum GameModeId { GM_Duel, GM_OneShot, GM_Fog, GM_Duo, GM_Waves, GM_Time, GM_Survive,
                  GM_Curse, GM_Thief, GM_Dawn,       // the long ones (nights.hpp), in the order of nights::Kind
                  GM_House,                          // the ordinary game in a house of its own (homes.hpp)
                  GM_Count };
inline constexpr bool LongMode(int m) { return m >= GM_Curse && m <= GM_Dawn; }

struct GameModeDef {
    const char* name;
    const char* desc;
    bool granny;      // she takes part (in the waves: from kGrannyWave on)
    bool gun;         // shotguns: the player's and Grandpa's
    bool rounds;      // first to N wins
    bool health;      // health and damage matter
};

inline constexpr GameModeDef kGameModes[GM_Count] = {
    {"Дуэль с Дедом", "Вы и Дед в доме, у обоих дробовики. Убили Деда — очко вам, он убил вас — очко ему. Матч идёт до заданного числа побед.",
     false, true, true, true},
    {"Один выстрел", "Та же дуэль, но любое попадание смертельно: и ваше, и его. Кто первым увидел, тот и выиграл раунд.",
     false, true, true, false},
    {"Дуэль в тумане", "Дом затянут туманом самой игры: Деда видно только вблизи. Слушайте шаги и стреляйте первым.",
     false, true, true, true},
    {"Двое на одного", "Дед с дробовиком и Гренни с битой против вас. Очко за каждого убитого. Гренни убивает, если догонит.",
     true, true, true, true},
    {"Волны", "Каждая волна крепче прошлой: у врагов больше здоровья, через волну они быстрее, с 4-й волны приходит Гренни. У вас 3 жизни.",
     true, true, false, true},
    {"На время", "3 минуты: убейте Деда как можно больше раз. Ваша смерть не заканчивает игру, но съедает время.",
     false, true, false, true},
    {"Выживание", "Без оружия. Гренни и Дед с тростью ищут вас и каждую минуту ускоряются. Продержитесь как можно дольше. В укрытии время не идёт.",
     true, false, false, false},
    {"Проклятый дом", "Каждую ночь новый дом. Соберите души, найдите выход и уйдите, пока вас не поймали. За ночь даётся усиление на выбор, но дом становится злее: проклятия, второй враг, кровавые ночи. Забег сохраняется.",
     true, false, false, false},
    {"Вор", "Выносите ценности из дома, где не спят. Тяжёлая сумка замедляет, добыча засчитывается только у выхода. За три ночи нужно набрать сумму контракта, а деньги можно тратить в лавке. Забег сохраняется.",
     true, false, false, false},
    {"До рассвета", "Генератор освещает дом, пока в нём есть топливо. Ищите канистры и носите их к генератору до шести утра: в темноте враги точно знают, где вы. С каждой ночью топлива нужно больше. Забег сохраняется.",
     true, false, false, false},
    {"Свой дом", "Обычная игра Гренни в другом доме: та же дверь с замками, машина, люк к паучихе и предметы, разложенные заново. Дом, сложность и остальное выбираются во вкладке «Дома».",
     false, false, false, false},
};
inline constexpr int kGrannyWave = 4, kWaveLives = 3;
inline constexpr float kTimeAttack = 180.f;
