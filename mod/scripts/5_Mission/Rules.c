// Profile limits apply across all routes. Wave indices start at zero.
class DSGWaveSettings
{
    bool enable = true;
    int minWave = 4;
    int maxWave = 16;
    int intervalSeconds = 30;
    int maxActive = 32;

    bool Valid()
    {
        return minWave >= 1 && minWave <= maxWave && maxWave <= 64 && maxActive >= 1 && maxActive <= 128 && intervalSeconds >= 1 && intervalSeconds <= 600;
    }

    int WaveSize(int wave, int alive)
    {
        if (!enable || alive >= maxActive)
            return 0;
        int count = minWave + 4 * wave;
        if (count > maxWave)
            count = maxWave;
        if (count > maxActive - alive)
            count = maxActive - alive;
        return count;
    }
}

// Pure match logic. Clock timestamps are integer milliseconds on the server.
class DSGHudTiming
{
    static int Warning(int age)
    {
        if (age >= 15000)
            return 2;
        if (age >= 4000)
            return 1;
        return 0;
    }
}

class DSGClock
{
    int attackDelaySeconds = 30;
    int minimumPlayers = 1;
    int minimumDefenders = 4;
    int additionalPlayerAttackerPercentage = 50;
    bool town = false;
    bool breach = false;
    bool overtime = true;
    int captureAt = 0;
    int phase = 0; // 0 lobby, 1 countdown, 2 active, 3 result, 4 cleanup
    int until = 0;
    int start = 0; // Attackers enter after defender preparation.
    int outcome = 0; // 1 attack, 2 defence, 3 abandoned, 4 deployment failure
    int roundNumber = 0;

    // Use the normal result and cleanup path even after a partial deployment.
    void AbortRound(int now)
    {
        if (phase != 2)
            return;
        phase = 3;
        outcome = 4;
        captureAt = 0;
        until = now + 5000;
    }

    bool ConfigureTeams(int minimum, int percentage)
    {
        if (minimum < 1 || minimum > 32 || percentage < 0 || percentage > 100)
            return false;
        minimumDefenders = minimum;
        additionalPlayerAttackerPercentage = percentage;
        return true;
    }

    int DefenceSize(int count)
    {
        if (town || breach)
            return count / 2;
        if (count <= minimumDefenders)
            return count;
        int excess = count - minimumDefenders;
        return count - (excess * additionalPlayerAttackerPercentage + 99) / 100;
    }

    int NextAIWave(int now, int interval)
    {
        if (now < start)
            return start;
        return now + interval - ((now - start) % interval);
    }

    // A completed lower always erases the entire hold. A raise must
    // finish before regulation ends, even when overtime is enabled.
    bool ChangeFlag(int now, bool raise, int holdSeconds)
    {
        if (!town || phase != 2 || now < start || (now >= until && !overtime))
            return false;
        if (raise)
        {
            if (captureAt != 0 || now >= until)
                return false;
            captureAt = now + holdSeconds * 1000;
        }
        else
        {
            if (captureAt == 0 || now >= captureAt)
                return false;
            captureAt = 0;
        }
        return true;
    }

    // Only continuous, uncontested control after the breach counts.
    void Secure(int now, bool controlled)
    {
        if (!breach || phase != 2)
            return;
        if (!controlled)
            captureAt = 0;
        else if (!captureAt)
            captureAt = now + 15000;
    }

    void Tick(int now, int ready, int remaining, int countdown, int duration, int result, int usAlive = 0)
    {
        if (phase == 0 && ready >= minimumPlayers)
        {
            phase = 1;
            until = now + countdown;
        }
        else if (phase == 1)
        {
            if (ready < minimumPlayers)
            {
                phase = 0;
                until = 0;
            }
            else if (now >= until)
            {
                roundNumber++;
                phase = 2;
                start = now + attackDelaySeconds * 1000;
                until = start + duration;
            }
        }
        else if (phase == 2)
        {
            // KMUC counts only deployed survivors on each side.
            if (breach)
            {
                if (!ready)
                    outcome = 3;
                else if (!usAlive)
                    outcome = 2;
                else if (!remaining || (captureAt && captureAt <= until && now >= captureAt))
                    outcome = 1;
                else if (now >= until)
                    outcome = 2;
            }
            else if (town)
            {
                if (ready == 0)
                    outcome = 3;
                else if (remaining == 0)
                    outcome = 2;
                else if (captureAt && now >= captureAt && (overtime || captureAt <= until))
                    outcome = 1;
                else if (now >= until && (!overtime || !captureAt))
                    outcome = 2;
            }
            else if (remaining == 0)
                outcome = 1;
            else if (ready == 0)
                outcome = 3;
            else if (now >= until)
                outcome = 2;
            if (outcome != 0)
            {
                phase = 3;
                until = now + result;
            }
        }
        else if (phase == 3 && now >= until)
        {
            phase = 4;
        }
        else if (phase == 4)
        {
            phase = 0;
            outcome = 0;
            until = 0;
            start = 0;
            captureAt = 0;
        }
    }
}

class DSGLife
{
    bool defender = false;
    bool deployed = false;
    int respawnAt = 0;

    int aiKills = 0;
    int playerKills = 0;

    void CreditKill(bool victimAI, bool victimDefender)
    {
        if (!deployed || defender == victimDefender)
            return;
        if (victimAI)
            aiKills++;
        else
            playerKills++;
    }

    void Assign(bool defence)
    {
        defender = defence;
        deployed = true;
    }

    void Lose(bool town = false, int now = 0, int delay = 0)
    {
        // Repeated death ticks and body replacement must not restart a timer.
        if (town && (deployed || !defender))
            respawnAt = now + delay;
        defender = town;
        deployed = false;
    }

    bool CanSpawn(int now, int attackStart)
    {
        return !deployed && now >= attackStart && now >= respawnAt;
    }
}

class DSGDraw
{
    int state = 1;

    int WeatherPreset(bool town)
    {
        int preset = Next(4);
        // Use the fog slot for a second chance of rain on night missions.
        if (town && preset == 3)
            return 2;
        return preset;
    }

    int Next(int limit)
    {
        // Park-Miller step with overflow-safe integer arithmetic.
        int nextValue = 16807 * (state % 127773) - 2836 * (state / 127773);
        if (nextValue <= 0)
            nextValue += 2147483647;
        state = nextValue;
        return state % limit;
    }
}
