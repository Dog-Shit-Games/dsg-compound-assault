// Pure match logic. Time values are integer milliseconds on the server.
class DSGClock
{
    int minimumPlayers = 1;
    int minimumDefenders = 0; // Zero selects the standalone PvP ratios.
    int additionalPlayerAttackerPercentage = 0;
    int phase = 0; // 0 lobby, 1 countdown, 2 active, 3 result, 4 cleanup
    int until = 0;
    int start = 0;
    int outcome = 0; // 1 attack, 2 defence, 3 abandoned
    int roundNumber = 0;

    bool ConfigurePractice(int minimum, int percentage)
    {
        if (minimum < 1 || minimum > 32 || percentage < 0 || percentage > 100)
            return false;
        minimumDefenders = minimum;
        additionalPlayerAttackerPercentage = percentage;
        return true;
    }

    int DefenceSize(int count, int cutoff, int small, int large)
    {
        if (minimumDefenders > 0)
        {
            if (count <= minimumDefenders)
                return count;
            int excess = count - minimumDefenders;
            return count - (excess * additionalPlayerAttackerPercentage + 99) / 100;
        }
        if (count == 0)
            return 0;
        // A solo defender or a duel keeps the round from ending on deployment.
        if (count < 3)
            return 1;
        int groupSize = large + 1;
        if (count <= cutoff)
            groupSize = small + 1;
        int seats = (2 * count + groupSize) / (2 * groupSize);
        if (seats < 1)
            return 1;
        if (2 * seats >= count)
            return (count - 1) / 2;
        return seats;
    }

    int Eligible(int now, int interval, bool waves)
    {
        if (!waves)
            return now + interval;
        return now + interval - ((now - start) % interval);
    }

    void Tick(int now, int ready, int remaining, int countdown, int duration, int result)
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
                start = now;
                until = now + duration;
            }
        }
        else if (phase == 2)
        {
            // The last elimination on the deadline tick wins over timeout.
            if (remaining == 0)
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
        }
    }
}

class DSGLife
{
    bool defender = false;
    bool deployed = false;
    int due = -1;

    void Assign(bool defence)
    {
        defender = defence;
        deployed = true;
        due = -1;
    }

    void Lose(int eligible)
    {
        // Duplicate death, body replacement and logout events cannot postpone a wave.
        if (!deployed && due >= 0)
            return;
        defender = false;
        deployed = false;
        due = eligible;
    }

    bool CanSpawn(int now)
    {
        return !deployed && due >= 0 && now >= due;
    }
}

class DSGDraw
{
    int state = 1;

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
