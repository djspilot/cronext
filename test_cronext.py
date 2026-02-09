#!/usr/bin/env python3
"""Tests voor de cronext C extension module."""

import unittest
from datetime import datetime
import cronext


class TestGetNextDatetime(unittest.TestCase):
    """Test cases voor get_next_datetime functie."""

    def test_every_minute(self):
        """Test '* * * * *' - elke minuut."""
        dt = datetime(2024, 1, 1, 12, 30)
        result = cronext.get_next_datetime("* * * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 12, 31))

    def test_specific_minute(self):
        """Test '30 * * * *' - elke 30e minuut."""
        dt = datetime(2024, 1, 1, 12, 0)
        result = cronext.get_next_datetime("30 * * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 12, 30))

    def test_specific_hour(self):
        """Test '0 9 * * *' - elke dag om 9:00."""
        dt = datetime(2024, 1, 1, 8, 0)
        result = cronext.get_next_datetime("0 9 * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 9, 0))

    def test_next_day_when_hour_passed(self):
        """Test dat we naar de volgende dag gaan als het uur al voorbij is."""
        dt = datetime(2024, 1, 1, 10, 0)
        result = cronext.get_next_datetime("0 9 * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 2, 9, 0))

    def test_specific_day_of_month(self):
        """Test '0 0 15 * *' - 15e van elke maand om middernacht."""
        dt = datetime(2024, 1, 10, 0, 0)
        result = cronext.get_next_datetime("0 0 15 * *", dt)
        self.assertEqual(result, datetime(2024, 1, 15, 0, 0))

    def test_next_month_when_day_passed(self):
        """Test dat we naar de volgende maand gaan als de dag voorbij is."""
        dt = datetime(2024, 1, 20, 0, 0)
        result = cronext.get_next_datetime("0 0 15 * *", dt)
        self.assertEqual(result, datetime(2024, 2, 15, 0, 0))

    def test_specific_month(self):
        """Test '0 0 1 6 *' - 1 juni om middernacht."""
        dt = datetime(2024, 1, 1, 0, 0)
        result = cronext.get_next_datetime("0 0 1 6 *", dt)
        self.assertEqual(result, datetime(2024, 6, 1, 0, 0))

    def test_weekday_monday(self):
        """Test '0 9 * * 1' - elke maandag om 9:00."""
        # 1 januari 2024 is een maandag
        dt = datetime(2024, 1, 1, 8, 0)
        result = cronext.get_next_datetime("0 9 * * 1", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 9, 0))

    def test_weekday_friday(self):
        """Test '0 17 * * 5' - elke vrijdag om 17:00."""
        # 5 januari 2024 is een vrijdag
        dt = datetime(2024, 1, 1, 0, 0)
        result = cronext.get_next_datetime("0 17 * * 5", dt)
        self.assertEqual(result, datetime(2024, 1, 5, 17, 0))

    def test_range_minutes(self):
        """Test '0-5 * * * *' - minuut 0 t/m 5."""
        dt = datetime(2024, 1, 1, 12, 3)
        result = cronext.get_next_datetime("0-5 * * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 12, 4))

    def test_range_hours(self):
        """Test '0 9-17 * * *' - elk uur van 9 t/m 17."""
        dt = datetime(2024, 1, 1, 8, 0)
        result = cronext.get_next_datetime("0 9-17 * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 9, 0))

    def test_step_minutes(self):
        """Test '*/15 * * * *' - elke 15 minuten."""
        dt = datetime(2024, 1, 1, 12, 10)
        result = cronext.get_next_datetime("*/15 * * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 12, 15))

    def test_step_hours(self):
        """Test '0 */2 * * *' - elk even uur."""
        dt = datetime(2024, 1, 1, 1, 0)
        result = cronext.get_next_datetime("0 */2 * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 2, 0))

    def test_list_values(self):
        """Test '0,30 * * * *' - minuut 0 en 30."""
        dt = datetime(2024, 1, 1, 12, 15)
        result = cronext.get_next_datetime("0,30 * * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 12, 30))

    def test_complex_expression(self):
        """Test complexe expressie '30 9 1,15 * 1-5'."""
        # Werkdagen, 1e en 15e van de maand, om 9:30
        dt = datetime(2024, 1, 1, 8, 0)  # Maandag 1 januari
        result = cronext.get_next_datetime("30 9 1,15 * 1-5", dt)
        self.assertEqual(result, datetime(2024, 1, 1, 9, 30))

    def test_year_rollover(self):
        """Test dat we naar het volgende jaar gaan indien nodig."""
        dt = datetime(2024, 12, 31, 23, 59)
        result = cronext.get_next_datetime("0 0 1 1 *", dt)
        self.assertEqual(result, datetime(2025, 1, 1, 0, 0))

    def test_leap_year_february(self):
        """Test 29 februari in een schrikkeljaar."""
        dt = datetime(2024, 2, 28, 0, 0)
        result = cronext.get_next_datetime("0 0 29 2 *", dt)
        self.assertEqual(result, datetime(2024, 2, 29, 0, 0))

    def test_invalid_cron_expression(self):
        """Test dat ongeldige cron expressies een ValueError geven."""
        dt = datetime(2024, 1, 1, 0, 0)
        with self.assertRaises(ValueError):
            cronext.get_next_datetime("invalid", dt)

    def test_invalid_datetime_type(self):
        """Test dat niet-datetime objecten een TypeError geven."""
        with self.assertRaises(TypeError):
            cronext.get_next_datetime("* * * * *", "not a datetime")

    def test_too_few_fields(self):
        """Test cron expressie met te weinig velden."""
        dt = datetime(2024, 1, 1, 0, 0)
        with self.assertRaises(ValueError):
            cronext.get_next_datetime("* * *", dt)


class TestEdgeCases(unittest.TestCase):
    """Edge cases en randgevallen."""

    def test_end_of_day(self):
        """Test gedrag aan het eind van de dag."""
        dt = datetime(2024, 1, 1, 23, 59)
        result = cronext.get_next_datetime("* * * * *", dt)
        self.assertEqual(result, datetime(2024, 1, 2, 0, 0))

    def test_end_of_month(self):
        """Test gedrag aan het eind van de maand."""
        dt = datetime(2024, 1, 31, 23, 59)
        result = cronext.get_next_datetime("* * * * *", dt)
        self.assertEqual(result, datetime(2024, 2, 1, 0, 0))

    def test_short_month(self):
        """Test dat dag 31 correct naar volgende maand gaat bij korte maanden."""
        dt = datetime(2024, 4, 30, 0, 0)
        result = cronext.get_next_datetime("0 0 31 * *", dt)
        self.assertEqual(result, datetime(2024, 5, 31, 0, 0))


if __name__ == '__main__':
    unittest.main(verbosity=2)
