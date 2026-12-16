#include "raylib.h"
#include "Engine.h"
#include "Player.h"
#include "Map.h"

int main() try
{
    Engine engine;
    Player player;
    Rules rules(std::string(GetApplicationDirectory()) + "campaign.scm");
    Map map(rules);

    engine.Init();

    while (!WindowShouldClose())
    {
        float deltaTime = GetFrameTime();

        if (map.progress == Progress::Advance)
        {
            map.LoadLevel(map.spec.successor);
            player.killCount = 0;
            player.x = 2.5f;
            player.y = 2.5f;
            player.health = 100;
        }

        if (map.progress != Progress::Victory)
        {
            player.Update(deltaTime, map);
            map.UpdateEnemies(player.x, player.y, player.health, deltaTime);
        }

        BeginDrawing();

        ClearBackground({40, 40, 40, 255});
        DrawRectangle(0, 300, 800, 300, {20, 20, 20, 255});

        engine.DrawGame(player, map, deltaTime);

        EndDrawing();
    }

    engine.Unload();
    return 0;
}
catch (const std::exception &error)
{
    TraceLog(LOG_ERROR, "Arthur: %s", error.what());
    return 1;
}
