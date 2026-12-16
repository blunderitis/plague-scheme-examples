(import (scheme base) (arcade warehouse))
(let ((on #t))
  (define-rule wrong (on 'belt) (step 1))
  (wrong 'belt))
