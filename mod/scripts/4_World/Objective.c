// Use the game's hold-to-interact animations and targeting. Only a pole
// marked by the mission replaces the ordinary incremental flag actions.
ref ScriptInvoker DSGFlagFinished = new ScriptInvoker;

modded class StaticFlagPole
{
    int m_DSGRaise;
    int m_DSGLower;
    bool m_DSGUp;

    void StaticFlagPole()
    {
        RegisterNetSyncVariableInt("m_DSGRaise", 0, 600);
        RegisterNetSyncVariableInt("m_DSGLower", 0, 600);
        RegisterNetSyncVariableBool("m_DSGUp");
    }

    void DSGSetFlag(bool raised)
    {
        m_DSGUp = raised;
        if (raised)
            AnimateFlagEx(0);
        else
            AnimateFlagEx(1);
        // Vanilla unlocks the cloth when fully lowered.
        GetInventory().SetSlotLock(InventorySlots.GetSlotIdFromString("Material_FPole_Flag"), true);
        SetSynchDirty();
    }

    bool DSGCanUse(PlayerBase player, bool raise)
    {
        if (!player || !player.IsAlive() || player.IsUnconscious() || raise == m_DSGUp)
            return false;
        if (vector.Distance(player.GetPosition(), GetPosition()) > 3)
            return false;
        if (raise)
            return player.m_DSGTeam == 1;
        return player.m_DSGTeam == 2;
    }
}

modded class ActionManipulateFlagCB
{
    override void CreateActionComponent()
    {
        StaticFlagPole pole = StaticFlagPole.Cast(m_ActionData.m_Target.GetObject());
        if (!pole || !pole.m_DSGRaise)
        {
            super.CreateActionComponent();
            return;
        }
        int seconds = pole.m_DSGRaise;
        if (pole.m_DSGUp)
            seconds = pole.m_DSGLower;
        m_ActionData.m_ActionComponent = new CAContinuousTime(seconds);
    }
}

modded class ActionRaiseFlag
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        StaticFlagPole pole = StaticFlagPole.Cast(target.GetObject());
        if (pole && pole.m_DSGRaise)
            return pole.DSGCanUse(player, true);
        return super.ActionCondition(player, target, item);
    }

    override void OnFinishProgressServer(ActionData action_data)
    {
        StaticFlagPole pole = StaticFlagPole.Cast(action_data.m_Target.GetObject());
        if (pole && pole.m_DSGRaise)
            DSGFlagFinished.Invoke(pole, action_data.m_Player, true);
        else
            super.OnFinishProgressServer(action_data);
    }
}

modded class ActionLowerFlag
{
    override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
    {
        StaticFlagPole pole = StaticFlagPole.Cast(target.GetObject());
        if (pole && pole.m_DSGRaise)
            return pole.DSGCanUse(player, false);
        return super.ActionCondition(player, target, item);
    }

    override void OnFinishProgressServer(ActionData action_data)
    {
        StaticFlagPole pole = StaticFlagPole.Cast(action_data.m_Target.GetObject());
        if (pole && pole.m_DSGRaise)
            DSGFlagFinished.Invoke(pole, action_data.m_Player, false);
        else
            super.OnFinishProgressServer(action_data);
    }
}
