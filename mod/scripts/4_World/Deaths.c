ref ScriptInvoker DSGDeaths = new ScriptInvoker;

modded class PlayerBase
{
    protected bool m_DSGReportedDeath;

    override void EEKilled(Object killer)
    {
        // Capture both identities and the weapon owner before death cleanup.
        if (GetGame().IsServer() && !m_DSGReportedDeath)
        {
            m_DSGReportedDeath = true;
            PlayerBase shooter = PlayerBase.Cast(killer);
            EntityAI source = EntityAI.Cast(killer);
            if (!shooter && source)
                shooter = PlayerBase.Cast(source.GetHierarchyRootPlayer());
            if (shooter && shooter != this)
                DSGDeaths.Invoke(this, shooter);
        }
        super.EEKilled(killer);
    }
}
