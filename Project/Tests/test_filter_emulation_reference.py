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


def solve_3x3(matrix, right):
    augmented = [list(row) + [value] for row, value in zip(matrix, right)]
    for column in range(3):
        pivot = max(range(column, 3), key=lambda row: abs(augmented[row][column]))
        augmented[column], augmented[pivot] = augmented[pivot], augmented[column]
        divisor = augmented[column][column]
        for index in range(column, 4):
            augmented[column][index] /= divisor
        for row in range(3):
            if row == column:
                continue
            factor = augmented[row][column]
            for index in range(column, 4):
                augmented[row][index] -= factor * augmented[column][index]
    return [augmented[row][3] for row in range(3)]


def fit_dc_sinusoid(samples, frequency_hz, sample_rate_hz):
    normal = [[0.0] * 3 for _ in range(3)]
    right = [0.0] * 3
    for index, sample in enumerate(samples):
        phase = 2.0 * math.pi * frequency_hz * index / sample_rate_hz
        basis = (1.0, math.cos(phase), math.sin(phase))
        for row in range(3):
            right[row] += sample * basis[row]
            for column in range(3):
                normal[row][column] += basis[row] * basis[column]
    dc, cosine, sine = solve_3x3(normal, right)
    return dc, complex(cosine, -sine)


def output_noise_weight(output_vpp, noise_vpp=0.010, minimum=0.02):
    if output_vpp <= 0.0:
        return minimum
    ratio = output_vpp / noise_vpp
    return minimum + (1.0 - minimum) * ratio / (1.0 + ratio)


def evaluate_continuous_model(numerator, denominator, frequency_hz):
    omega = 2.0 * math.pi * frequency_hz
    numerator_value = complex(
        numerator[0] - numerator[2] * omega * omega,
        numerator[1] * omega)
    denominator_value = complex(
        denominator[0] - denominator[2] * omega * omega,
        denominator[1] * omega)
    return numerator_value / denominator_value


def refine_normalized_bandpass_lm(initial, frequencies, measured,
                                  reference_hz=10_000.0):
    coefficient = list(initial)  # [b1, a1, a2]
    damping = 1.0e-3

    def response(values, frequency):
        b1, a1, a2 = values
        normalized = frequency / reference_hz
        return (1j * b1 * normalized /
                (1.0 + 1j * a1 * normalized -
                 a2 * normalized * normalized))

    def objective(values):
        return sum((reference_hz / frequency) *
                   abs(sample - response(values, frequency)) ** 2
                   for frequency, sample in zip(frequencies, measured))

    for _ in range(20):
        normal = [[0.0] * 3 for _ in range(3)]
        right = [0.0] * 3
        for frequency, sample in zip(frequencies, measured):
            normalized = frequency / reference_hz
            denominator = (1.0 + 1j * coefficient[1] * normalized -
                           coefficient[2] * normalized * normalized)
            fitted = response(coefficient, frequency)
            residual = sample - fitted
            jacobian = (
                1j * normalized / denominator,
                -fitted * (1j * normalized / denominator),
                -fitted * (-normalized * normalized / denominator),
            )
            weight = reference_hz / frequency
            for row in range(3):
                right[row] += weight * (
                    jacobian[row].real * residual.real +
                    jacobian[row].imag * residual.imag)
                for column in range(3):
                    normal[row][column] += weight * (
                        jacobian[row].real * jacobian[column].real +
                        jacobian[row].imag * jacobian[column].imag)

        accepted = False
        for _ in range(8):
            damped = [row[:] for row in normal]
            for index in range(3):
                damped[index][index] += damping * (
                    abs(normal[index][index]) + 1.0e-12)
            delta = solve_3x3(damped, right)
            candidate = [value + step
                         for value, step in zip(coefficient, delta)]
            if candidate[1] > 0.0 and candidate[2] > 0.0 and \
                    objective(candidate) < objective(coefficient):
                coefficient = candidate
                damping = max(damping * 0.25, 1.0e-12)
                accepted = True
                break
            damping *= 10.0
        if not accepted:
            break
    return coefficient, objective(initial), objective(coefficient)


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

    def test_joint_dc_sinusoid_fit_on_fractional_period_window(self):
        sample_rate = 1_000_000.0
        frequency = 1_250.0  # 1000 samples contain 1.25 periods.
        input_dc, input_amp, input_phase = 1.037, 0.91, 0.43
        output_dc, output_amp, output_phase = 0.984, 0.37, -0.71
        input_samples = [
            input_dc + input_amp * math.cos(
                2.0 * math.pi * frequency * n / sample_rate + input_phase)
            for n in range(1000)
        ]
        output_samples = [
            output_dc + output_amp * math.cos(
                2.0 * math.pi * frequency * n / sample_rate + output_phase)
            for n in range(1000)
        ]

        fitted_input_dc, input_phasor = fit_dc_sinusoid(
            input_samples, frequency, sample_rate)
        fitted_output_dc, output_phasor = fit_dc_sinusoid(
            output_samples, frequency, sample_rate)
        transfer = output_phasor / input_phasor
        expected = (output_amp / input_amp) * complex(
            math.cos(output_phase - input_phase),
            math.sin(output_phase - input_phase))

        self.assertAlmostEqual(fitted_input_dc, input_dc, places=10)
        self.assertAlmostEqual(fitted_output_dc, output_dc, places=10)
        self.assertAlmostEqual(transfer.real, expected.real, places=10)
        self.assertAlmostEqual(transfer.imag, expected.imag, places=10)

    def test_output_noise_weight_is_smooth_and_nonzero(self):
        self.assertAlmostEqual(output_noise_weight(0.0), 0.02)
        self.assertAlmostEqual(output_noise_weight(0.010), 0.51)
        self.assertGreater(output_noise_weight(0.100), 0.90)
        self.assertLess(output_noise_weight(0.100), 1.0)

    def test_fit_diagnostic_anchor_indices_and_response(self):
        anchor_frequencies = (1_000, 5_000, 10_000, 20_000,
                              50_000, 100_000, 150_000, 200_000)
        indices = [(frequency - 1_000) // 50
                   for frequency in anchor_frequencies]
        self.assertEqual(indices, [0, 80, 180, 380, 980, 1980, 2980, 3980])

        cutoff_hz = 20_000.0
        response = evaluate_continuous_model(
            (1.0, 0.0, 0.0),
            (1.0, 1.0 / (2.0 * math.pi * cutoff_hz), 0.0),
            cutoff_hz)
        self.assertAlmostEqual(abs(response), 1.0 / math.sqrt(2.0), places=12)
        self.assertAlmostEqual(math.degrees(math.atan2(response.imag,
                                                        response.real)),
                               -45.0, places=12)

    def test_lm_refines_reported_bandpass_linear_fit(self):
        frequencies = (1_000, 5_000, 10_000, 20_000,
                       50_000, 100_000, 150_000, 200_000)
        magnitudes = (0.051464, 0.267787, 0.556809, 0.753862,
                      0.330063, 0.162305, 0.109538, 0.082477)
        phases = (84.948919, 69.144403, 43.881383, -15.008491,
                  -66.978276, -83.145057, -89.599535, -94.715325)
        measured = [magnitude * complex(math.cos(math.radians(phase)),
                                        math.sin(math.radians(phase)))
                    for magnitude, phase in zip(magnitudes, phases)]
        reference_rad = 2.0 * math.pi * 10_000.0
        initial = (4.712322318e-6 * reference_rad,
                   4.258784122e-6 * reference_rad,
                   4.799851814e-11 * reference_rad * reference_rad)

        refined, initial_error, refined_error = refine_normalized_bandpass_lm(
            initial, frequencies, measured)

        self.assertLess(refined_error, initial_error * 0.001)
        self.assertAlmostEqual(refined[0], 0.5269, places=3)
        self.assertAlmostEqual(refined[1], 0.6781, places=3)
        self.assertAlmostEqual(refined[2], 0.3404, places=3)


if __name__ == "__main__":
    unittest.main(verbosity=2)
