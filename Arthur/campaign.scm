;; Each level lists its kill target, successor (#f ends the game), and spawn groups.
(define campaign
  '#((8  2  (wizard 10))
     (10 3  (goblin 6) (wizard 4))
     (20 4  (skeleton 10) (goblin 5) (wizard 5))
     (25 5  (mushroom 12) (skeleton 8) (goblin 5))
     (40 #f (eye 15) (mushroom 10) (skeleton 5) (goblin 5) (wizard 5))))

(define (level-spec level)
  (vector-ref campaign (- level 1)))

(define (on-kill level kills)
  (let ((spec (level-spec level)))
    (cond ((< kills (car spec)) 'continue)
          ((cadr spec) 'advance)
          (else 'victory))))

;; A wander timer alternates rest and motion outside chase range.
(define (enemy-action distance wandering? timer-expired?)
  (cond ((< distance 1.5) 'attack)
        ((< distance 15) 'chase)
        ((if timer-expired? (not wandering?) wandering?) 'wander)
        (else 'idle)))
