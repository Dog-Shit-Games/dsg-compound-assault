// Expansion checks hostility in both directions, including human East groups.
modded class eAIFactionEast
{
    override bool IsFriendly(notnull eAIFaction other)
    {
        return other.IsInherited(eAIFactionBrawlers) || super.IsFriendly(other);
    }
}

modded class eAIFactionBrawlers
{
    override bool IsFriendly(notnull eAIFaction other)
    {
        return other.IsInherited(eAIFactionEast) || super.IsFriendly(other);
    }
}
