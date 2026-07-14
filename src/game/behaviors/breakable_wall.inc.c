// breakable_wall.c.inc

void bhv_wf_breakable_wall_loop(void) {
    if (!sync_object_is_initialized(o->oSyncID)) {
        sync_object_init(o, SYNC_DISTANCE_ONLY_EVENTS);
        sync_object_init_field(o, o->oBreakableWallForce);
    }

    if (o->oBreakableWallForce || gMarioStates[0].action == ACT_SHOT_FROM_CANNON) {
        cur_obj_become_tangible();
        bool localHit = obj_check_if_collided_with_object(o, gMarioObject);
        if (o->oBreakableWallForce || localHit) {
            if (!o->oBreakableWallForce) {
                o->oBreakableWallForce = TRUE;
                network_send_object(o);
                struct SyncObject* so = sync_object_get(o->oSyncID);
                if (so) { so->syncDeathEvent = FALSE; }
            }
            if (cur_obj_has_behavior(bhvWfBreakableWallRight))
                play_puzzle_jingle();
            if (gServerSettings.betterBATW && localHit && cur_obj_has_behavior(bhvWfBreakableWallLeft))
                play_character_sound(&gMarioStates[0], CHAR_SOUND_DOH);
            create_sound_spawner(SOUND_GENERAL_WALL_EXPLOSION);
            o->oInteractType = 8;
            if (gServerSettings.betterBATW && localHit && cur_obj_has_behavior(bhvWfBreakableWallRight)) {
                // launch the wall-breaker upward instead of hurting them
                set_mario_action(&gMarioStates[0], ACT_SPAWN_SPIN_AIRBORNE, 0);
                set_camera_mode(gMarioStates[0].area->camera, gMarioStates[0].area->camera->defMode, 1);
                gMarioStates[0].vel[1] = 32.0f;
            } else {
                o->oDamageOrCoinValue = 1;
            }
            obj_explode_and_spawn_coins(80.0f, 0);
        }
    } else
        cur_obj_become_intangible();
}
