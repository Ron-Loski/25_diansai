"""Host-side reference checks for the Stage-1 MCU sample stream.

These tests exercise the protocol and numerical rules independently of HAL.
The production firmware is additionally compiled by Keil as part of acceptance.
"""

import math
import unittest


SAMPLE_RATE_HZ = 1_250_000
BUFFER_SAMPLES = 256
HALF_SAMPLES = 128
DAC_ZERO_CODE = 8339
DAC_TOP_CODE = 15955
DAC_MAX_V = 2.4
BYPASS_ADC_MAX_CODE = 2978


def voltage_to_dac_code(voltage):
    if not math.isfinite(voltage):
        return DAC_ZERO_CODE
    if voltage <= 0.0:
        return DAC_ZERO_CODE
    if voltage >= DAC_MAX_V:
        return DAC_TOP_CODE
    scaled = DAC_ZERO_CODE + voltage * (DAC_TOP_CODE - DAC_ZERO_CODE) / DAC_MAX_V
    return int(scaled + 0.5)


def bypass_adc_to_dac_code(adc_code):
    if adc_code > BYPASS_ADC_MAX_CODE:
        return DAC_TOP_CODE
    numerator = adc_code * (DAC_TOP_CODE - DAC_ZERO_CODE) * 11
    denominator = 4095 * 8
    return DAC_ZERO_CODE + (numerator + denominator // 2) // denominator


def pack_frame(dac_code, sequence):
    sample = dac_code & 0x3FFF
    parity = sample.bit_count() & 1
    return (0x55 << 8) | (sequence & 0xFF), (parity << 14) | sample


def df2t(samples, b, a):
    s1 = 0.0
    s2 = 0.0
    output = []
    for value in samples:
        y = b[0] * value + s1
        s1 = b[1] * value - a[0] * y + s2
        s2 = b[2] * value - a[1] * y
        output.append(y)
    return output


def direct_form(samples, b, a):
    x1 = x2 = y1 = y2 = 0.0
    output = []
    for x0 in samples:
        y0 = b[0] * x0 + b[1] * x1 + b[2] * x2 - a[0] * y1 - a[1] * y2
        output.append(y0)
        x2, x1 = x1, x0
        y2, y1 = y1, y0
    return output


def jury_stable(a1, a2):
    return (1.0 + a1 + a2 > 0.0 and
            1.0 - a1 + a2 > 0.0 and
            1.0 - a2 > 0.0)


def parse_command_stream(data):
    """Reference behavior for the firmware CR/LF/CRLF line parser."""
    line = []
    commands = []
    for char in data:
        if char in "\r\n":
            if line:
                commands.append("".join(line))
                line.clear()
        else:
            line.append(char)
    return commands


class FilterEmulationReferenceTests(unittest.TestCase):
    def test_rate_and_ping_pong_geometry(self):
        self.assertEqual(37_500_000 // 30, SAMPLE_RATE_HZ)
        self.assertEqual(240_000_000 // 192, SAMPLE_RATE_HZ)
        self.assertEqual(BUFFER_SAMPLES, 2 * HALF_SAMPLES)
        self.assertAlmostEqual(HALF_SAMPLES / SAMPLE_RATE_HZ, 102.4e-6)
        self.assertAlmostEqual(BUFFER_SAMPLES / SAMPLE_RATE_HZ, 204.8e-6)

    def test_bypass_voltage_mapping_and_clipping(self):
        self.assertEqual(voltage_to_dac_code(-1.0), DAC_ZERO_CODE)
        self.assertEqual(voltage_to_dac_code(0.0), DAC_ZERO_CODE)
        self.assertEqual(voltage_to_dac_code(1.2), 12147)
        self.assertEqual(voltage_to_dac_code(2.4), DAC_TOP_CODE)
        self.assertEqual(voltage_to_dac_code(9.0), DAC_TOP_CODE)
        self.assertEqual(voltage_to_dac_code(float("nan")), DAC_ZERO_CODE)
        self.assertEqual(voltage_to_dac_code(float("inf")), DAC_ZERO_CODE)

    def test_integer_bypass_matches_voltage_mapping(self):
        for adc_code in range(BYPASS_ADC_MAX_CODE + 1):
            voltage = adc_code * 3.3 / 4095
            self.assertLessEqual(
                abs(bypass_adc_to_dac_code(adc_code) -
                    voltage_to_dac_code(voltage)), 1)
        self.assertEqual(bypass_adc_to_dac_code(0), DAC_ZERO_CODE)
        self.assertEqual(bypass_adc_to_dac_code(4095), DAC_TOP_CODE)

    def test_frame_marker_sequence_wrap_and_even_parity(self):
        for sequence, sample in ((0x00, 0), (0x7F, 0x1234),
                                 (0xFF, 0x3FFF), (0x00, 0x2000)):
            word0, word1 = pack_frame(sample, sequence)
            self.assertEqual(word0 >> 8, 0x55)
            self.assertEqual(word0 & 0xFF, sequence)
            self.assertEqual(word1 & 0x3FFF, sample)
            self.assertEqual(word1.bit_count() & 1, 0)

    def test_iir_impulse_matches_direct_form(self):
        # Stable low-pass-like biquad; signs follow 1 + A1*z^-1 + A2*z^-2.
        b = (0.0200833656, 0.0401667312, 0.0200833656)
        a = (-1.5610180758, 0.6413515381)
        impulse = [1.0] + [0.0] * 511
        expected = direct_form(impulse, b, a)
        actual = df2t(impulse, b, a)
        self.assertTrue(jury_stable(*a))
        self.assertLess(max(abs(x - y) for x, y in zip(actual, expected)), 1e-13)

    def test_iir_stable_sine(self):
        b = (0.0200833656, 0.0401667312, 0.0200833656)
        a = (-1.5610180758, 0.6413515381)
        samples = [0.8 * math.sin(2.0 * math.pi * 25_000 * n / SAMPLE_RATE_HZ)
                   for n in range(10_000)]
        output = df2t(samples, b, a)
        self.assertTrue(all(math.isfinite(value) for value in output))
        self.assertLess(max(abs(value) for value in output), 1.0)

    def test_invalid_models_are_rejected(self):
        self.assertFalse(jury_stable(0.0, 1.0))
        self.assertFalse(jury_stable(2.1, 0.5))
        self.assertFalse(jury_stable(-2.1, 0.5))

    def test_half_buffer_sequence_order(self):
        sequence = 0
        halves = []
        for _ in range(4):
            half = []
            for _ in range(HALF_SAMPLES):
                half.append(pack_frame(0x2000, sequence)[0] & 0xFF)
                sequence = (sequence + 1) & 0xFF
            halves.append(half)
        self.assertEqual(halves[0], list(range(0, 128)))
        self.assertEqual(halves[1], list(range(128, 256)))
        self.assertEqual(halves[2], list(range(0, 128)))

    def test_command_parser_accepts_cr_lf_and_crlf(self):
        self.assertEqual(parse_command_stream("EmulateStatus\r"),
                         ["EmulateStatus"])
        self.assertEqual(parse_command_stream("EmulateStatus\n"),
                         ["EmulateStatus"])
        self.assertEqual(
            parse_command_stream("EmulateBypass\r\nEmulateStatus\r\n"),
            ["EmulateBypass", "EmulateStatus"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
