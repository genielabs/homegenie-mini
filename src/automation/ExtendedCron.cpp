/*
 * HomeGenie-Mini (c) 2018-2024 G-Labs
 *
 *
 * This file is part of HomeGenie-Mini (HGM).
 *
 *  HomeGenie-Mini is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  HomeGenie-Mini is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with HomeGenie-Mini.  If not, see <http://www.gnu.org/licenses/>.
 *
 *
 * Authors:
 * - Generoso Martello <gene@homegenie.it>
 *
 *
 * Releases:
 * - 2024-04-20 Initial release
 *
 */

#include "ExtendedCron.h"
#include "Scheduler.h"
#include "SolarTime.h"
#include "ZoneRule.h"
#include <limits>

namespace Automation {

    // Minute coordinates relative to the UTC midnight of a civil date.
    // A POSIX seasonal rule changes offset at most once around that date.
    struct CivilDay {
        time_t day;
        int before, after, change = 0;

        static int offset(time_t instant) {
            struct tm local, utc;
            localtime_r(&instant, &local);
            gmtime_r(&instant, &utc);
            return ZoneRule::difference(local, utc);
        }

        explicit CivilDay(time_t midnight) : day(midnight) {
            // Include switches at midnight, even at the extremes of UTC +/-14.
            int low = -14 * 60 - 1, high = 1440 + 14 * 60;
            const auto limit = (std::numeric_limits<time_t>::max)();
            if (day > limit - high * 60) high = (limit - day) / 60;
            before = offset(day + low * 60);
            after = offset(day + high * 60);
            if (before == after) return;
            while (high - low > 1) {
                int mid = low + (high - low) / 2;
                if (offset(day + mid * 60) == before) low = mid;
                else high = mid;
            }
            change = high + after; // first wall minute after the switch
        }

        // Prefer the second occurrence in a fold. A missing minute maps
        // forward by the size of the gap using the pre-transition offset.
        time_t at(int minute) const {
            return day + (minute - (minute < change ? before : after)) * 60;
        }

        time_t boundary(int minute) const {
            // A repeated midnight starts at its first occurrence.
            if (after < before && minute == change) return day + (minute - before) * 60;
            return at(minute);
        }
    };

    time_t ExtendedCron::civilTimestamp(struct tm local) {
        if (local.tm_hour < 0 || local.tm_hour > 23 || local.tm_min < 0 || local.tm_min > 59 ||
            local.tm_sec < 0 || local.tm_sec > 59) return time_t(-1);
        const int minute = local.tm_hour * 60 + local.tm_min;
        const int second = local.tm_sec;
        // Resolve the date at noon so libc does not choose which repeated
        // minute starts a preview, or normalize a missing minute backwards.
        local.tm_hour = 12;
        local.tm_min = local.tm_sec = 0;
        local.tm_isdst = -1;
        const time_t noon = mktime(&local);
        if (noon == time_t(-1)) return noon;
        const time_t day = SolarTime::utcMidnight(noon);
        if (day > (std::numeric_limits<time_t>::max)() - minute * 60 - second) return time_t(-1);
        return day + minute * 60 + second;
    }

    time_t ExtendedCron::resolveCivil(time_t civil) {
        if (civil == time_t(-1)) return civil;
        const int seconds = civil % 86400;
        return CivilDay(civil - seconds).at(seconds / 60) + seconds % 60;
    }

    bool ExtendedCron::IsScheduling(time_t date, String& cronExpression)
    {
        // collect() expands day-dependent expressions before clipping. Keep
        // only the requested minute, even on a 25-hour day.
        return getScheduling(date, date, cronExpression).size() != 0;
    }

    time_t ExtendedCron::normalizeStartTime(time_t timestamp) {
        return timestamp - (timestamp % 60);
    }
    time_t ExtendedCron::normalizeEndTime(time_t timestamp) {
        return normalizeStartTime(timestamp) + 59;
    }

    LinkedList<time_t> ExtendedCron::getScheduling(time_t dateStart, time_t dateEnd, String& cronExpression, int recursionCount)
    {
        LinkedList<time_t> result;
        collect(result, normalizeStartTime(dateStart), normalizeStartTime(dateEnd), cronExpression, recursionCount);
        return result;
    }

    // One entry per query level. Consecutive shifted windows often share a date.
    struct ExtendedCron::SolarDay {
        enum Event { Noon, Sunrise, Sunset };
        time_t midnight = -1;
        int16_t minutes[3];

        void append(LinkedList<time_t>& hits, Event event, time_t start, time_t end, time_t offset) {
            // Search the unshifted interval, then move each hit back into the
            // requested local day. The offset is elapsed time, even across DST.
            time_t day = SolarTime::utcMidnight(start - offset);
            const time_t last = offset ? SolarTime::utcMidnight(end - offset) : day;
            for (; day <= last; day += 86400) {
                if (day != midnight) {
                    struct tm date;
                    gmtime_r(&day, &date);
                    double noon, rise, set;
                    calcSunriseSunset(date.tm_year + 1900, date.tm_mon + 1, date.tm_mday,
                                      Config::zone.latitude, Config::zone.longitude, noon, rise, set);
                    minutes[Noon] = SolarTime::minutes(noon);
                    minutes[Sunrise] = SolarTime::minutes(rise);
                    minutes[Sunset] = SolarTime::minutes(set);
                    midnight = day;
                }
                if (minutes[event] == INT16_MIN) continue;
                const time_t hit = day + minutes[event] * 60 + offset;
                if (hit >= start && hit <= end) hits.add(hit);
            }
        }
    };

    // Use one local calendar day per range, just like IsScheduling. Drain the
    // expression tree into the caller's list before starting the next day.
    void ExtendedCron::collect(LinkedList<time_t>& output, time_t first, time_t last,
                               const String& expression, int depth)
    {
        if (first > last) return;
        SolarDay solar;
        if (expression.indexOf('>') < 0 && expression.indexOf('@') < 0) {
            evaluate(output, first, last, first, last, expression, depth, solar);
        } else {
            const time_t end = SolarTime::utcMidnight(last);
            for (time_t day = SolarTime::utcMidnight(first); day <= end; day += 86400) {
                const CivilDay clock(day);
                evaluate(output, clock.boundary(0), clock.boundary(1440) - 60,
                         first, last, expression, depth, solar);
                if (day == end) break;
            }
        }
        output.sort(occurrencesCompare);
    }

    void ExtendedCron::evaluate(LinkedList<time_t>& output, time_t dateStart, time_t dateEnd,
                                time_t first, time_t last, String cronExpression, int recursionCount, SolarDay& solar)
    {
        dateEnd = normalizeEndTime(dateEnd);
        // '[' and ']' are just aesthetic alias for '(' and ')'
        cronExpression.replace("[", "(");
        cronExpression.replace("]", ")");

        String specialChars = "() ;&:|>%!";
        unsigned int charIndex = 0;
        auto rootEvalNode = new EvalNode();
        auto evalNode = rootEvalNode;
        while (charIndex < cronExpression.length())
        {
            char token = cronExpression.charAt(charIndex);
            if (token == '\t' || token == '\r' || token == '\n')
                token = ' ';
            if (specialChars.indexOf(token) >= 0)
            {
                switch (token)
                {
                    case '(':
                        evalNode->Child = new EvalNode(evalNode);
                        evalNode = (EvalNode*)evalNode->Child;
                        break;

                    case ')':
                        if (evalNode->Parent != nullptr)
                        {
                            evalNode = (EvalNode*)evalNode->Parent;
                        }
                        else
                        {
                            //masterControlProgram.HomeGenie.MigService.RaiseEvent(this,
                            //    Domains.HomeAutomation_HomeGenie,
                            //    SourceModule.Scheduler, cronExpression, Properties.SchedulerError,
                            //    JsonConvert.SerializeObject("Unbalanced parenthesis in '" + cronExpression + "'"));
                            // TODO: throw error?  -->  "Unbalanced parenthesis in '" + cronExpression + "'"
                            delete rootEvalNode;
                            return;
                        }
                        break;

                    case ';': // AND
                    case '&': // AND
                    case ':': // OR
                    case '|': // OR
                    case '>': // TO
                    case '%': // NOT
                    case '!': // NOT
                        // collect operator and switch to next node
                        evalNode->Operator = token;
                        evalNode->Sibling = new EvalNode((EvalNode*)evalNode->Parent);
                        evalNode = (EvalNode*)evalNode->Sibling;
                        break;
                }

                charIndex++;
                continue;
            }

            String currentExpression = String(token);
            charIndex++;
            while (charIndex < cronExpression.length()) // collecting plain cron expression
            {
                token = cronExpression[charIndex];
                if (token != ' ' && specialChars.indexOf(token) >= 0)
                {
                    break;
                }

                currentExpression += token;
                charIndex++;
            }

            currentExpression.trim();
            if (currentExpression.isEmpty())
                continue;

            if (currentExpression.startsWith("#"))
            {
                // TODO: ...?
            }
            else if (currentExpression.startsWith("@"))
            {
                // example:
                //   @SolarTimes.Sunset + 30
                int addMinutes = 0;
                if (currentExpression.indexOf('+') > 0)
                {
                    auto addMin = currentExpression.substring(currentExpression.lastIndexOf('+'));
                    removeWhiteSpaces(addMin);
                    addMinutes = addMin.toInt();
                    currentExpression = currentExpression.substring(0, currentExpression.lastIndexOf('+'));
                }
                else if (currentExpression.indexOf('-') > 0)
                {
                    auto addMin = currentExpression.substring(currentExpression.lastIndexOf('-'));
                    removeWhiteSpaces(addMin);
                    addMinutes = addMin.toInt();
                    currentExpression = currentExpression.substring(0, currentExpression.lastIndexOf('-'));
                }
                auto eventName = currentExpression.substring(1);
                removeWhiteSpaces(eventName);
                const time_t offset = time_t(addMinutes) * 60;
                if (eventName == "SolarTimes.Sunrise") {
                    solar.append(evalNode->Occurrences, SolarDay::Sunrise, dateStart, dateEnd, offset);
                } else
                if (eventName == "SolarTimes.Sunset") {
                    solar.append(evalNode->Occurrences, SolarDay::Sunset, dateStart, dateEnd, offset);
                } else
                if (eventName == "SolarTimes.SolarNoon") {
                    solar.append(evalNode->Occurrences, SolarDay::Noon, dateStart, dateEnd, offset);
                } else {

                    if (recursionCount < EXTENDED_CRON_MAX_EVAL_RECURSION) {
                        auto eventItem = Scheduler::find(eventName.c_str());
                        if (eventItem && eventItem->isEnabled) {
                            auto& hits = evalNode->Occurrences;
                            collect(hits, dateStart - offset, normalizeStartTime(dateEnd) - offset,
                                    eventItem->cronExpression, recursionCount + 1);
                            if (offset != 0) {
                                for (int i = 0; i < hits.size(); ++i)
                                    hits.set(i, hits.get(i) + offset);
                            }
                        }
                    }
                }
            }
            else
            {
                getNextOccurrences(evalNode->Occurrences, dateStart, dateEnd, currentExpression);
            }
        }

        auto result = evalNodes(rootEvalNode);
        while (result->size()) {
            const time_t hit = result->shift();
            if (hit >= first && hit <= last) output.add(hit);
        }
        delete rootEvalNode;
    }

    static bool matchesMinute(const cron_expr& expr, int minute) {
        return minute >= 0 && minute < 1440 &&
               cron_get_bit(expr.hours, minute / 60) && cron_get_bit(expr.minutes, minute % 60);
    }

    void ExtendedCron::getNextOccurrences(LinkedList<time_t>& occurrences, time_t dateStart, time_t dateEnd, const String& cronExpression)
    {
        cron_expr expr{};
        const char* err = nullptr;
        cron_parse_expr(cronExpression.c_str(), &expr, &err);
        // The scheduler samples minute boundaries even with a seconds field.
        if (err || !cron_get_bit(expr.seconds, 0)) return;

        const time_t last = SolarTime::utcMidnight(dateEnd);
        for (time_t day = SolarTime::utcMidnight(dateStart); day <= last; day += 86400) {
            struct tm date;
            gmtime_r(&day, &date);
            if (cron_matches_day(&expr, &date)) {
                const CivilDay clock(day);
                const int gap = clock.after - clock.before;
                for (int h = 0; h < 24; ++h) {
                    const bool selected = cron_get_bit(expr.hours, h);
                    if (!selected && (gap <= 0 || h * 60 >= clock.change + gap ||
                                      (h + 1) * 60 <= clock.change)) continue;
                    for (int m = 0; m < 60; ++m) {
                        const int minute = h * 60 + m;
                        // Merge skipped times into their destination in chronological
                        // order. If both minutes match, issue the action just once.
                        if (minute >= clock.change - gap && minute < clock.change) continue;
                        const bool shifted = minute >= clock.change && minute < clock.change + gap;
                        if (!(selected && cron_get_bit(expr.minutes, m)) &&
                            !(shifted && matchesMinute(expr, minute - gap))) continue;
                        const time_t hit = clock.at(minute);
                        if (hit >= dateStart && hit <= dateEnd) occurrences.add(hit);
                    }
                }
            }
            if (day == last) break;
        }
    }

    LinkedList<time_t>* ExtendedCron::evalNodes(EvalNode* currentNode)
    {
        auto occurs = &currentNode->Occurrences;
        if (currentNode->Child != nullptr)
        {
            occurs = evalNodes((EvalNode*)currentNode->Child);
        }
        if (currentNode->Sibling != nullptr && currentNode->Operator != ' ' && currentNode->Operator != '\0')
        {
            auto matchList = evalNodes((EvalNode*)currentNode->Sibling);
            if (currentNode->Operator == ':' || currentNode->Operator == '|')
            {
                // Include occurrences (OR)
                for (auto o : *matchList)
                    occurs->add(o);
            }
            else if (currentNode->Operator == '%' || currentNode->Operator == '!')
            {
                // Exclude occurrences (NOT)
                for (auto o : *matchList) {
                    for (int i = 0; i < occurs->size(); i++) {
                        auto oo = occurs->get(i);
                        if (oo == o) {
                            occurs->remove(i);
                            break;
                        }
                    }
                }
            }
            else if (currentNode->Operator == ';' || currentNode->Operator == '&')
            {
                // Intersect occurrences (AND)
                for (int i = occurs->size() - 1; i >= 0; i--) {
                    auto oo = occurs->get(i);
                    bool exists = false;
                    for (auto o : *matchList) {
                        if (oo == o) {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) occurs->remove(i);
                }
            }
            else if (currentNode->Operator == '>')
            {
                if (matchList->size() > 0 && occurs->size() > 0)
                {
                    time_t start = occurs->get(occurs->size() - 1); // last
                    time_t end = matchList->get(0); // first
                    const CivilDay clock(SolarTime::utcMidnight(start));
                    const time_t midnight = clock.boundary(0);
                    const time_t tomorrow = clock.boundary(1440);
                    time_t inc = start;
                    while (tomorrow > midnight && start >= midnight && start < tomorrow) {
                        inc += 60;
                        if (inc >= tomorrow) inc = midnight;
                        if (inc == end || inc == start) break;
                        occurs->add(inc);
                    }
                    for (auto o: *matchList) {
                        occurs->add(o);
                    }
                }
            }
        }
        return occurs;
    }

    void ExtendedCron::removeWhiteSpaces(String &s) {
        s.replace(" ", "");
        s.replace("\t", "");
        s.replace("\v", "");
        s.replace("\f", "");
        s.replace("\r", "");
        s.replace("\n", "");
    }

}