import Camera

namespace Gameplay

open Camera

-- gameserver/src/udp_server.cpp:105-143. Conversions supplied by the native
-- JSON/number libraries are inputs; the choices between them are modeled.
inductive Scalar (α : Type) where
  | missing
  | text (s : String)
  | boolean (b : Bool)
  | integer (n : Int) (asDouble : α)
  | decimal (x : α) (asInt : Int) (printed : String)

variable {α : Type}

def asText (fallback : String) : Scalar α → String
  | .missing => fallback
  | .text s => s
  | .boolean b => if b then "1" else "0"
  | .integer n _ => toString n
  | .decimal _ _ printed => printed

def number : Scalar α → Option α
  | .integer _ x | .decimal x _ _ => some x
  | _ => none

def asInt (fallback : Int) : Scalar α → Int
  | .integer n _ | .decimal _ n _ => n
  | _ => fallback

theorem nonnumeric (s : Scalar α) (h : number s = none) (fallback : Int) :
    asInt fallback s = fallback := by
  cases s <;> simp_all [number, asInt]

-- Lines 144-163. Missing, null and unrelated field types share a fallback.
inductive VectorField (α : Type) where
  | missing
  | array (values : List (Scalar α))
  | object (x y z : Scalar α)

def vector (old : Vec3 α) : VectorField α → Vec3 α
  | .array (x :: y :: z :: _) =>
    match number x, number y, number z with
    | some a, some b, some c => (a, b, c)
    | _, _, _ => old
  | .object x y z =>
    ((number x).getD old.1, (number y).getD old.2.1, (number z).getD old.2.2)
  | _ => old

theorem vectorForms (old : Vec3 α) (x y z : Scalar α) (xs : List (Scalar α))
    {a b c : α} (hx : number x = some a) (hy : number y = some b)
    (hz : number z = some c) :
    vector old (.array (x :: y :: z :: xs)) = (a, b, c) ∧
    vector old (.object x y z) = (a, b, c) := by
  simp [vector, hx, hy, hz]

theorem vectorStable (old : Vec3 α) (v : VectorField α) :
    vector (vector old v) v = vector old v := by
  cases v with
  | missing => rfl
  | object x y z =>
    cases h : number x <;> cases k : number y <;> cases l : number z <;>
      simp [vector, h, k, l]
  | array xs =>
    match xs with
    | [] | [_] | [_, _] => rfl
    | x :: y :: z :: _ =>
      cases h : number x <;> cases k : number y <;> cases l : number z <;>
        simp only [vector, h, k, l]

-- Lines 529-535. Resolve partial object components against the current view.
def adjust (v : View α) (fov : Scalar α) (pos rot : VectorField α) (preset : Scalar α) :=
  update v ⟨number fov, some (vector v.position pos), some (vector v.rotation rot),
    asText "" preset⟩

theorem adjustmentStable (v : View α) (fov : Scalar α) (pos rot : VectorField α)
    (preset : Scalar α) :
    adjust (adjust v fov pos rot preset) fov pos rot preset = adjust v fov pos rot preset := by
  by_cases h : asText "" preset = "" <;> cases k : number fov <;>
    simp [adjust, update, h, k, vectorStable]

structure Player (α : Type) where
  pos : Vec3 α
  vel : Vec3 α
  score : Int

structure Tick (α : Type) where
  pos : VectorField α
  vel : VectorField α
  delta : Scalar α

-- Lines 495-520, after selection of the player. Scores are representable sums.
def step (p : Player α) (t : Tick α) : Player α :=
  ⟨vector p.pos t.pos, vector p.vel t.vel, p.score + asInt 0 t.delta⟩

theorem scoreHistory (p : Player α) (ts : List (Tick α)) :
    (ts.foldl step p).score = p.score + (ts.map (fun t => asInt 0 t.delta)).sum := by
  induction ts generalizing p with
  | nil => simp
  | cons t ts ih => simp [ih, step, Int.add_assoc]

def fields (p : Player α) := (p.pos, p.vel, p.score)

def snapshot (acc : List (Vec3 α × Vec3 α × Int)) :
    List (Player α) → List (Vec3 α × Vec3 α × Int)
  | [] => acc
  | p :: ps => snapshot (acc ++ [fields p]) ps

theorem snapshotOrder (ps : List (Player α)) (acc : List (Vec3 α × Vec3 α × Int)) :
    snapshot acc ps = acc ++ ps.map fields := by
  induction ps generalizing acc with
  | nil => simp [snapshot]
  | cons p ps ih => simp [snapshot, ih, List.append_assoc]

theorem tickReport (before after : List (Player α)) (p : Player α) (t : Tick α) :
    let next := step p t
    (snapshot [] (before ++ next :: after))[before.length]? =
      some (next.pos, next.vel, p.score + asInt 0 t.delta) := by
  simp [snapshotOrder, List.getElem?_append_right, fields, step]

end Gameplay
