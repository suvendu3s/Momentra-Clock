#include "clock_schedule.h"
#include "clock_magic_time.h"
#include <string.h>

void clock_schedule_init(clock_schedule_t *schedule)
{
    schedule->last_minute = INT64_MIN;
    schedule->timezone[0] = '\0';
}

bool clock_night_quiet_active(const clock_config_t *config, int64_t unix_seconds,
                              bool time_valid)
{
    if (!config || !config->quiet_enabled || !time_valid || unix_seconds < 0) {
        return false;
    }
    int32_t offset;
    if (!clock_timezone_offset(config->timezone_primary, unix_seconds, &offset)) {
        return false;
    }
    int64_t local_seconds = unix_seconds + offset;
    int64_t minute = local_seconds >= 0 ? local_seconds / 60 : (local_seconds - 59) / 60;
    unsigned minute_of_day = (unsigned)((minute % (24 * 60) + 24 * 60) % (24 * 60));
    unsigned hour = minute_of_day / 60;
    unsigned start = config->quiet_start_hour;
    unsigned end = config->quiet_end_hour;
    if (start == end) return false;
    if (start < end) return hour >= start && hour < end;
    return hour >= start || hour < end;
}

clock_events_t clock_schedule_check(clock_schedule_t *schedule, const clock_config_t *config,
                                    int64_t unix_seconds, bool time_valid)
{
    clock_events_t events = {0};
    if (!time_valid || unix_seconds < 0) {
        return events;
    }

    int32_t offset;
    if (!clock_timezone_offset(config->timezone_primary, unix_seconds, &offset)) return events;
    if (strcmp(schedule->timezone, config->timezone_primary) != 0) {
        strcpy(schedule->timezone, config->timezone_primary);
        schedule->last_minute = INT64_MIN;
    }
    /* Local-minute tracking suppresses repeated minutes after an NTP or DST rollback. */
    int64_t local_seconds = unix_seconds + offset;
    int64_t minute = local_seconds >= 0 ? local_seconds / 60 : (local_seconds - 59) / 60;
    if (minute <= schedule->last_minute) {
        return events;
    }
    schedule->last_minute = minute;
    if (clock_night_quiet_active(config, unix_seconds, time_valid)) {
        return events;
    }
    unsigned minute_of_day = (minute % (24 * 60) + 24 * 60) % (24 * 60);
    unsigned hour = minute_of_day / 60;
    unsigned minute_of_hour = minute_of_day % 60;
    events.hourly = config->hourly_enabled && minute_of_hour == 0;
    bool use_12h = config->format_12h && !config->timezone_secondary_enabled;
    events.magic = config->magic_enabled &&
        clock_magic_classify((int)hour, (int)minute_of_hour, use_12h) != CLOCK_MAGIC_NONE;
    for (unsigned i = 0; i < CLOCK_ALARM_COUNT; ++i) {
        const clock_alarm_t *alarm = &config->alarms[i];
        if (alarm->enabled && alarm->hour == hour && alarm->minute == minute_of_hour) {
            events.alarms |= 1U << i;
        }
    }
    return events;
}
