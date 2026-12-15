import { MATERIALS } from '../../src/engine/materials';
const fs = (m: (typeof MATERIALS)[number]) => !m ? 8 : m.brittle ? 2 : m.sound === 'metal' ? 16 : m.sound === 'wood' ? 10 : m.sound === 'leaf' ? 6 : m.tension > 10e3 ? 9 : 6.5;
for (const name of process.argv.slice(2)) { const m = MATERIALS.find((q) => q && q.name === name); console.log(name, m ? `sound ${m.sound} tension ${m.tension} brittle ${!!m.brittle} fs ${fs(m)}` : 'not found'); }
