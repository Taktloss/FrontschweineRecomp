/* "Original": the picture as the console drew it. The improvements the player has chosen stay set and are only done
 * without for a while. All of it is picture, the game computes the same in both. Main thread, while a game runs. */
#ifndef HM_LOOK_H
#define HM_LOOK_H

#include <string>

namespace hm {

class Look {
public:
    /* once a picture; aspect: the shape of the picture the player has chosen */
    void tick(bool original, bool shadows, bool online, const std::string &aspect);
    void restore();                          /* before the picture goes away */

private:
    void leave_improvements();
    bool plain_ = false, narrow_ = false;
    int hd_ = 1, edges_ = 0, textures_ = 0;
    char values_[8][32] = {};
    std::string aspect_;
};

/* "4:3", "16:9" or "21:9", told to the running game */
void show_aspect(const std::string &);

}
#endif
