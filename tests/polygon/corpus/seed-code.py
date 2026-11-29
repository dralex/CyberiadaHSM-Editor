def classify(x):
	if x > 0:
	    return "positive"
	else:
		  return "non-positive"


def run(values):
  total = 0
  for v in values:
        total += classify(v) is not None
  return total
