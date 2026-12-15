// Round records saved to the artifact's own database, so a round played on
// a real device (a phone included) can be read back without copy and paste.
// Only inside the Claude artifact viewer, where `window.claude.use('db')`
// exists; anywhere else (a local file, the test harness) it does nothing.
// The pause menu turns it off; what is saved is the Copy round record.

interface DocRef { set(value: unknown): Promise<unknown> }
interface Db { doc(path: string): DocRef }

export class RoundSync {
  enabled = true;
  /** saves that the database accepted */
  saved = 0;
  lastError = '';
  private db: Db | null = null;
  private busy = false;
  private pending: { id: string; rec: unknown } | null = null;

  constructor() {
    const c = (window as unknown as { claude?: { use?: (n: string) => Promise<unknown> } }).claude;
    if (!c || typeof c.use !== 'function') return;
    c.use('db').then((db) => { this.db = (db as Db | null) ?? null; this.flush(); }, () => { /* not served here */ });
  }

  /** the database answered: saves will go somewhere */
  get available(): boolean { return !!this.db; }

  /** save (or replace) one round's record; one write in flight per round, the latest wins */
  save(id: string, rec: unknown): void {
    if (!this.enabled) return;
    this.pending = { id, rec };
    this.flush();
  }

  private flush(): void {
    if (!this.db || this.busy || !this.pending) return;
    const { id, rec } = this.pending;
    this.pending = null;
    this.busy = true;
    let p: Promise<unknown>;
    try { p = this.db.doc('rounds/' + id).set(rec); } catch (e) { p = Promise.reject(e); }
    p.then(() => { this.saved++; this.lastError = ''; }, (e) => { this.lastError = String(e).slice(0, 200); })
      .finally(() => { this.busy = false; this.flush(); });
  }
}

/** a document id for a round: time-ordered, no separators that a path would split on */
export function roundId(now = Date.now()): string {
  return 'r' + now.toString(36) + Math.floor(Math.random() * 36 ** 4).toString(36).padStart(4, '0');
}
