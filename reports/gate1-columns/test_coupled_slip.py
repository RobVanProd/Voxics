"""Hand-solvable controls for the offline terminal-slip diagnostic."""
import unittest

import numpy as np

from coupled_slip import solve


class SlipTests(unittest.TestCase):
    def check(self, w, q, expected):
        x, _, converged = solve(np.array(w), np.array(q), np.zeros(len(q)), .7)
        self.assertTrue(converged)
        np.testing.assert_allclose(x, expected, atol=1e-9, rtol=0)

    def test_single_contact(self):
        self.check(np.eye(3), [1., 3., 4.], [0., 0., 0.])  # separating
        self.check(np.eye(3), [-2., .6, -.8], [2., -.6, .8])  # sticking
        self.check(np.eye(3), [-2., 3., 4.], [2., -.84, -1.12])  # sliding

    def test_normal_tangent_feedback(self):
        # A tangent changes normal speed: lambda = 1.65 + .25*1.4 = 2.
        self.check([[1., .25, 0.], [.25, 1., 0.], [0., 0., 2.]],
                   [-1.65, 1.4, 0.], [2., -1.4, 0.])

    def test_two_interfaces(self):
        # Unit masses over ground. First sticks, second slides at +.2.
        w = np.kron([[1., -1.], [-1., 2.]], np.eye(3))
        self.check(w, [-1., .3, 0., 0., .6, 0.], [2., -1., 0., 1., -.7, 0.])

    def test_duplicate_rows(self):
        # Reaction split need not be unique. Check the physical resultant.
        w = np.kron(np.ones((2, 2)), np.eye(3))
        x, _, converged = solve(w, np.array([-2., 3., 4.]*2), np.zeros(6), .7)
        self.assertTrue(converged)
        np.testing.assert_allclose(x[:3]+x[3:], [2., -.84, -1.12], atol=1e-9, rtol=0)


if __name__ == '__main__':
    unittest.main()
