#include "../Zhiyu/battery_review.hpp"
#include <cassert>
#include <cstdio>
using namespace lab::battery;
int main(){
 // Synthetic numbers only, never applied to board calibration.
 auto a=review(1900,3300,2650,4200,2275,3750,-1);assert(a.plausible&&a.fitOk&&!a.uiReady&&a.predicted==3750&&a.residual==0);
 auto b=review(1900,3300,2650,4200,2275,3790,0);assert(b.fitOk&&b.uiReady&&b.residual==40);
 assert(!review(1900,3300,3134,4450,2275,3750,1).plausible); // measured USB rail remains rejected
 assert(!review(1900,3300,2650,4200,2275,3850,1).fitOk);
 assert(!review(1900,3300,1950,4200,1930,3750,1).fitOk);
 assert(!review(1900,3300,2650,4200,2800,3750,1).fitOk);
 assert(!review(1900,3300,2650,4600,2275,3750,1).fitOk);
 assert(!review(1900,3300,2650,4200,2275,3750,2).fitOk);
 assert(review(1900,3300,2650,4200,2275,3750,0).c.valid());
 // A measured partial span may be fit for diagnostics; it is not authorization to extrapolate UI bands.
 auto partial=review(1900,3300,2500,3900,2200,3600,0);assert(partial.fitOk&&!partial.uiReady);
 int v[7]{};assert(parseReview("1900 3300 2650 4200 2275 3750 -1",v)&&v[6]==-1);
 assert(!parseReview("1900 3300 2650 4200 2275 3750 0 extra",v));assert(!parseReview("1900 3300 2650 4200 2275 3750",v));
 assert(!parseReview("19000000000 3300 2650 4200 2275 3750 0",v));assert(!parseReview("-1900 3300 2650 4200 2275 3750 0",v));
 assert(!parseReview("1900 3300 2650 4200 2275 3750 0;",v));
 puts("PASS independent three-point voltage review, no saturation extrapolation, unknown charge, partial span, malformed input, no calibration state change");
}
