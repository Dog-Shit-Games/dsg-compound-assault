// The server sends a complete snapshot only to the matching identity.
const int DSG_STATUS_RPC = 49800317;

modded class MissionGameplay
{
    protected Widget m_DSGRoot;
    protected TextWidget m_DSGText;
    protected TextWidget m_DSGKills;
    protected int m_DSGReceived;
    protected int m_DSGWarning;
    protected int m_DSGNormalColor;
    protected string m_DSGLastKills;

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
            if (m_DSGKills)
                m_DSGNormalColor = m_DSGKills.GetColor();
            m_DSGText = TextWidget.Cast(m_DSGRoot.FindAnyWidget("Status"));
        }
        if (m_DSGText)
            m_DSGText.SetText(message.param1);
        m_DSGLastKills = message.param2;
        m_DSGWarning = 0;
        if (m_DSGKills)
        {
            m_DSGKills.SetColor(m_DSGNormalColor);
            m_DSGKills.SetText(message.param2);
        }
        m_DSGReceived = GetGame().GetTime();
        m_DSGRoot.Show(true);
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);
        if (!m_DSGKills)
            return;
        int warning = DSGHudTiming.Warning(GetGame().GetTime() - m_DSGReceived);
        if (!warning || warning == m_DSGWarning)
            return;
        m_DSGWarning = warning;
        if (warning == 1)
        {
            m_DSGKills.SetColor(ARGB(255, 255, 220, 60));
            m_DSGKills.SetText("SERVER UPDATE DELAYED   /   " + m_DSGLastKills);
        }
        else
        {
            m_DSGKills.SetColor(ARGB(255, 255, 90, 90));
            m_DSGKills.SetText("MISSION UNRESPONSIVE   /   " + m_DSGLastKills);
        }
    }

    override void OnMissionFinish()
    {
        DayZGame.Event_OnRPC.Remove(DSGReceive);
        if (m_DSGRoot)
            m_DSGRoot.Unlink();
        super.OnMissionFinish();
    }
}
