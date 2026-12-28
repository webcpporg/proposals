# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""GEN-049 and GEN-050. Exercise the plan audit with WebCPP report objects."""
import unittest

import lanes
from verify_lane import verify


class Audit(unittest.TestCase):
    def setUp(self):
        self.plan = ['**passed** obj/test.test', 'run-and-compare obj/example.output']
        self.lane = lanes.Lane('native')
        for kind, path, command in [('run', 'test.test', 'testing%testing.capture-output'),
                                    ('example', 'example.output', 'webcpp%run-and-compare')]:
            build = lanes.Build('obj', 'obj/' + path)
            build.actions.append(lanes.Action(command, 0, build.root, '', ''))
            row = lanes.Row('hash', kind == 'example', path.split('.')[0], kind, [build])
            self.lane.rows[row.id] = row
        self.test = self.lane.rows['hash/test']
        self.build = self.test.builds[0]

    def test_complete(self):
        self.lane.rows['hash/inactive'] = lanes.Row('hash', False, 'inactive', 'compile')
        self.assertEqual(verify(self.lane, self.plan), {'run': 1, 'example': 1})

    def test_partial(self):
        for plan in [[], self.plan[:1], self.plan * 2, self.plan + ['**passed** missing.test']]:
            with self.subTest(plan=plan), self.assertRaises(ValueError):
                verify(self.lane, plan)
        self.test.builds.append(self.build)
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan)

    def test_no_runtime_evidence(self):
        self.build.actions.clear()
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan)

    def test_no_examples(self):
        del self.lane.rows['hash/example/example']
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan[:1])

    def test_failed_example(self):
        self.lane.rows['hash/example/example'].builds[0].actions[0].status = 1
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan)

    def test_failure(self):
        self.build.kind = 'run'
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan)
        self.build.kind = lanes.PASS
        self.lane.outside.append(lanes.Action('compile', 1, 'foreign.o', '', ''))
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan)

    def test_negative(self):
        build = lanes.Build('obj', 'obj/link.test')
        row = lanes.Row('hash', False, 'link', 'link-fail', [build])
        self.lane.rows[row.id] = row
        self.plan.append('**passed** obj/link.test')
        build.actions = [lanes.Action('gcc%gcc.compile.c++', 1, 'obj/link.o', '', '')]
        with self.assertRaises(ValueError):
            verify(self.lane, self.plan)
        build.actions = [lanes.Action('gcc%gcc.link', 1, 'obj/link', '', '')]
        self.assertEqual(verify(self.lane, self.plan)['link-fail'], 1)


if __name__ == '__main__':
    unittest.main()
