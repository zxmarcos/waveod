// What each of the app's three quick knobs turns, chosen by the player and kept on this device per preset. The
// pedal does not tell the app its own quick knobs' assignments, so these are the app's; "pedal" turns the pedal's own.

export type Target =
  | { kind: 'volume' }
  | { kind: 'bpm' }
  | { kind: 'pedal' }
  | { kind: 'param'; slot: number; block: string; k: number };

const KEY = 'phone.quick';

class Quick {
  private all = $state<Record<number, (Target | null)[]>>(JSON.parse(localStorage.getItem(KEY) ?? '{}'));

  get(preset: number, n: number): Target | null { return this.all[preset]?.[n - 1] ?? null; }

  set(preset: number, n: number, target: Target | null) {
    const three = [...(this.all[preset] ?? [null, null, null])];
    three[n - 1] = target;
    this.all[preset] = three;
    localStorage.setItem(KEY, JSON.stringify(this.all));
  }
}

export const quick = new Quick();
