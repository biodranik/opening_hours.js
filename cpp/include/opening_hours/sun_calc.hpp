// Sunrise/sunset calculations for opening_hours
#pragma once

#include "types.hpp"
#include <cmath>
#include <numbers>

namespace opening_hours {

// Sun position calculation results
struct SunTimes {
    std::optional<TimePoint> dawn;      // Civil twilight start
    std::optional<TimePoint> sunrise;
    std::optional<TimePoint> solar_noon;
    std::optional<TimePoint> sunset;
    std::optional<TimePoint> dusk;      // Civil twilight end
};

// Calculate sun times for a given date and location
// Based on NOAA solar calculator algorithms
class SunCalc {
public:
    static constexpr double kDegToRad = std::numbers::pi / 180.0;
    static constexpr double kRadToDeg = 180.0 / std::numbers::pi;

    // Calculate all sun times for a date at a location
    [[nodiscard]] static SunTimes calculate(
        std::chrono::year_month_day date,
        double latitude,
        double longitude,
        int timezone_offset_minutes = 0  // UTC offset in minutes
    ) {
        SunTimes result;

        // Julian day calculation
        int year = static_cast<int>(date.year());
        unsigned month = static_cast<unsigned>(date.month());
        unsigned day = static_cast<unsigned>(date.day());

        double jd = julian_day(year, month, day);
        double t = julian_century(jd);

        // Solar calculations
        double eqTime = equation_of_time(t);
        double decl = sun_declination(t);

        // Solar noon
        double noon_offset = (720.0 - 4.0 * longitude - eqTime + timezone_offset_minutes) / 1440.0;
        result.solar_noon = day_fraction_to_time(date, noon_offset);

        // Sunrise/sunset (solar zenith = 90.833 degrees for atmospheric refraction)
        auto sunrise_sunset = calculate_rise_set(date, latitude, longitude, 90.833, eqTime, decl, timezone_offset_minutes);
        result.sunrise = sunrise_sunset.first;
        result.sunset = sunrise_sunset.second;

        // Dawn/dusk (civil twilight, solar zenith = 96 degrees)
        auto dawn_dusk = calculate_rise_set(date, latitude, longitude, 96.0, eqTime, decl, timezone_offset_minutes);
        result.dawn = dawn_dusk.first;
        result.dusk = dawn_dusk.second;

        return result;
    }

    // Get minutes from midnight for a specific sun event
    [[nodiscard]] static int16_t get_event_minutes(
        std::chrono::year_month_day date,
        double latitude,
        double longitude,
        TimeValue::Type event_type,
        int timezone_offset_minutes = 0
    ) {
        auto times = calculate(date, latitude, longitude, timezone_offset_minutes);

        std::optional<TimePoint> event_time;
        switch (event_type) {
            case TimeValue::Type::Dawn:    event_time = times.dawn; break;
            case TimeValue::Type::Sunrise: event_time = times.sunrise; break;
            case TimeValue::Type::Sunset:  event_time = times.sunset; break;
            case TimeValue::Type::Dusk:    event_time = times.dusk; break;
            default: break;
        }

        if (!event_time) {
            // Fallback values when sun doesn't rise/set (polar regions)
            switch (event_type) {
                case TimeValue::Type::Dawn:    return 5 * 60 + 30;  // 05:30
                case TimeValue::Type::Sunrise: return 6 * 60;       // 06:00
                case TimeValue::Type::Sunset:  return 18 * 60;      // 18:00
                case TimeValue::Type::Dusk:    return 18 * 60 + 30; // 18:30
                default: return 12 * 60;  // noon
            }
        }

        // Convert to minutes from midnight
        auto tp = *event_time;
        auto dp = std::chrono::floor<std::chrono::days>(tp);
        auto time_since_midnight = tp - dp;
        return static_cast<int16_t>(
            std::chrono::duration_cast<std::chrono::minutes>(time_since_midnight).count()
        );
    }

private:
    // Julian day number
    [[nodiscard]] static double julian_day(int year, unsigned month, unsigned day) {
        if (month <= 2) {
            year -= 1;
            month += 12;
        }
        int A = year / 100;
        int B = 2 - A + A / 4;
        return std::floor(365.25 * (year + 4716)) +
               std::floor(30.6001 * (month + 1)) +
               day + B - 1524.5;
    }

    // Julian century from J2000.0
    [[nodiscard]] static double julian_century(double jd) {
        return (jd - 2451545.0) / 36525.0;
    }

    // Equation of time in minutes
    [[nodiscard]] static double equation_of_time(double t) {
        double epsilon = obliquity_correction(t);
        double l0 = geometric_mean_longitude(t);
        double e = eccentricity_earth_orbit(t);
        double m = geometric_mean_anomaly(t);

        double y = std::tan(epsilon * kDegToRad / 2.0);
        y *= y;

        double sin2l0 = std::sin(2.0 * l0 * kDegToRad);
        double cos2l0 = std::cos(2.0 * l0 * kDegToRad);
        double sin4l0 = std::sin(4.0 * l0 * kDegToRad);
        double sinm = std::sin(m * kDegToRad);
        double sin2m = std::sin(2.0 * m * kDegToRad);

        double eqTime = y * sin2l0 - 2.0 * e * sinm + 4.0 * e * y * sinm * cos2l0 -
                        0.5 * y * y * sin4l0 - 1.25 * e * e * sin2m;

        return kRadToDeg * eqTime * 4.0;  // in minutes
    }

    // Sun declination in degrees
    [[nodiscard]] static double sun_declination(double t) {
        double e = obliquity_correction(t);
        double lambda = sun_apparent_longitude(t);
        double sint = std::sin(e * kDegToRad) * std::sin(lambda * kDegToRad);
        return kRadToDeg * std::asin(sint);
    }

    // Hour angle for sunrise/sunset
    [[nodiscard]] static std::optional<double> hour_angle(double lat, double decl, double zenith) {
        double latRad = lat * kDegToRad;
        double declRad = decl * kDegToRad;
        double zenithRad = zenith * kDegToRad;

        double cosHA = (std::cos(zenithRad) / (std::cos(latRad) * std::cos(declRad))) -
                       std::tan(latRad) * std::tan(declRad);

        if (cosHA < -1.0 || cosHA > 1.0) {
            return std::nullopt;  // Sun doesn't rise/set
        }
        return kRadToDeg * std::acos(cosHA);
    }

    // Calculate sunrise and sunset times
    [[nodiscard]] static std::pair<std::optional<TimePoint>, std::optional<TimePoint>>
    calculate_rise_set(
        std::chrono::year_month_day date,
        double latitude,
        double longitude,
        double zenith,
        double eqTime,
        double decl,
        int tz_offset_minutes
    ) {
        auto ha = hour_angle(latitude, decl, zenith);
        if (!ha) {
            return {std::nullopt, std::nullopt};
        }

        double sunrise_minutes = 720.0 - 4.0 * (longitude + *ha) - eqTime + tz_offset_minutes;
        double sunset_minutes = 720.0 - 4.0 * (longitude - *ha) - eqTime + tz_offset_minutes;

        return {
            day_fraction_to_time(date, sunrise_minutes / 1440.0),
            day_fraction_to_time(date, sunset_minutes / 1440.0)
        };
    }

    // Convert fraction of day to TimePoint
    [[nodiscard]] static TimePoint day_fraction_to_time(
        std::chrono::year_month_day date,
        double fraction
    ) {
        auto sys_days = std::chrono::sys_days{date};
        auto minutes = static_cast<int>(fraction * 1440.0);
        return sys_days + std::chrono::minutes{minutes};
    }

    // Obliquity correction
    [[nodiscard]] static double obliquity_correction(double t) {
        double e0 = 23.0 + (26.0 + (21.448 - t * (46.8150 + t * (0.00059 - t * 0.001813))) / 60.0) / 60.0;
        double omega = 125.04 - 1934.136 * t;
        return e0 + 0.00256 * std::cos(omega * kDegToRad);
    }

    // Geometric mean longitude of sun
    [[nodiscard]] static double geometric_mean_longitude(double t) {
        double l0 = 280.46646 + t * (36000.76983 + 0.0003032 * t);
        while (l0 > 360.0) l0 -= 360.0;
        while (l0 < 0.0) l0 += 360.0;
        return l0;
    }

    // Geometric mean anomaly of sun
    [[nodiscard]] static double geometric_mean_anomaly(double t) {
        return 357.52911 + t * (35999.05029 - 0.0001537 * t);
    }

    // Eccentricity of earth's orbit
    [[nodiscard]] static double eccentricity_earth_orbit(double t) {
        return 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
    }

    // Sun's equation of center
    [[nodiscard]] static double sun_equation_of_center(double t) {
        double m = geometric_mean_anomaly(t);
        double mrad = m * kDegToRad;
        return std::sin(mrad) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
               std::sin(2 * mrad) * (0.019993 - 0.000101 * t) +
               std::sin(3 * mrad) * 0.000289;
    }

    // Sun's true longitude
    [[nodiscard]] static double sun_true_longitude(double t) {
        return geometric_mean_longitude(t) + sun_equation_of_center(t);
    }

    // Sun's apparent longitude
    [[nodiscard]] static double sun_apparent_longitude(double t) {
        double o = sun_true_longitude(t);
        double omega = 125.04 - 1934.136 * t;
        return o - 0.00569 - 0.00478 * std::sin(omega * kDegToRad);
    }
};

}  // namespace opening_hours
