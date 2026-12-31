// The real gear the original's amps and cabs are based on ("Marshall JCM800" for Brit 800), by the catalog's id. The
// pedal shows the same table (tools/gen_gear.py makes src/ui/gear.c from it).
import table from './gear.json' with { type: 'json' };

const gear = new Map(table.map((g) => [Number(g.id), g.gear]));

/** the gear of a model, or '' when there is none to tell */
export const gearOf = (id: number) => gear.get(id) ?? '';
