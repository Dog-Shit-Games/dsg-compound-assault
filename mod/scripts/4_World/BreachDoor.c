// Keep the native reader, keycard wear, sirens and host-configured delay.
// Only the KMUC door claimed for the round gets these restrictions.
modded class Jmc_Security_Door
{
    bool m_DSGBreach;
    int m_DSGOpensAt;

    void Jmc_Security_Door()
    {
        RegisterNetSyncVariableBool("m_DSGBreach");
    }

    void DSGReset(bool active)
    {
        ScriptCallQueue queue = GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM);
        queue.Remove(OpenSecDoors);
        queue.Remove(CloseSecDoors);
        queue.Remove(StartSpawnZombies);
        queue.Remove(StartSirens);
        queue.Remove(StartCloseDoors);
        m_DSGBreach = active;
        m_DSGOpensAt = 0;
        CloseSecDoors();
    }

    override void StartSpawnZombies()
    {
        if (!m_DSGBreach)
            super.StartSpawnZombies();
    }

    override void StartCloseDoors()
    {
        if (!m_DSGBreach)
            super.StartCloseDoors();
    }

    bool DSGCanSwipe(PlayerBase player)
    {
        if (!player || !player.IsAlive() || player.IsUnconscious() || player.m_DSGTeam != 1)
            return false;
        Jmc_Keycard card = Jmc_Keycard.Cast(player.GetItemInHands());
        if (!card || card.IsDamageDestroyed() || IsSecDoorOpen() || !CanChangeDoorState())
            return false;
        vector pos = player.GetPosition();
        return pos[0] < GetPosition()[0] && vector.Distance(pos, GetPosition()) < 9;
    }
}

modded class ActionOpenSecurityDoor
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!super.ActionCondition(player, target, item))
            return false;
        Jmc_Security_Door door = Jmc_Security_Door.Cast(target.GetObject());
        return door && (!door.m_DSGBreach || door.DSGCanSwipe(player));
    }

    override void OnStartServer(ActionData action_data)
    {
        Jmc_Security_Door door = Jmc_Security_Door.Cast(action_data.m_Target.GetObject());
        if (door && door.m_DSGBreach)
        {
            if (!door.DSGCanSwipe(action_data.m_Player))
                return;
            door.m_DSGOpensAt = GetGame().GetTime() + GetSecurityConfig().door_open_cooldown * 1000;
        }
        super.OnStartServer(action_data);
    }
}

modded class ActionCloseSecurityDoor
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        if (!super.ActionCondition(player, target, item))
            return false;
        Jmc_Security_Door door = Jmc_Security_Door.Cast(target.GetObject());
        return door && !door.m_DSGBreach;
    }
}
