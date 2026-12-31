// The server sends a complete snapshot only to the matching identity.
const int DSG_STATUS_RPC = 49800317;

modded class MissionGameplay
{
    protected Widget m_DSGRoot;
    protected TextWidget m_DSGText;
    protected TextWidget m_DSGKills;
    protected int m_DSGReceived;

    override void OnInit()
    {
        super.OnInit();
        DayZGame.Event_OnRPC.Remove(DSGReceive);
        DayZGame.Event_OnRPC.Insert(DSGReceive);
    }

    void DSGReceive(PlayerIdentity sender, Object target, int rpcType, ParamsReadContext ctx)
    {
        if (rpcType != DSG_STATUS_RPC || GetGame().IsServer() || sender)
            return;
        Param2<string, string> message = new Param2<string, string>("", "");
        if (!ctx.Read(message))
            return;
        if (!m_DSGRoot)
        {
            m_DSGRoot = GetGame().GetWorkspace().CreateWidgets("dsg/assault/gui/assault.layout");
            if (!m_DSGRoot)
                return;
            m_DSGKills = TextWidget.Cast(m_DSGRoot.FindAnyWidget("Kills"));
            m_DSGText = TextWidget.Cast(m_DSGRoot.FindAnyWidget("Status"));
        }
        if (m_DSGText)
            m_DSGText.SetText(message.param1);
        if (m_DSGKills)
            m_DSGKills.SetText(message.param2);
        m_DSGReceived = GetGame().GetTime();
        m_DSGRoot.Show(true);
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        if (m_DSGRoot && GetGame().GetTime() - m_DSGReceived > 4000)
            m_DSGRoot.Show(false);
    }

    override void OnMissionFinish()
    {
        DayZGame.Event_OnRPC.Remove(DSGReceive);
        if (m_DSGRoot)
            m_DSGRoot.Unlink();
        super.OnMissionFinish();
    }
}
