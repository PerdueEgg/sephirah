/* Our own written lines over the PlayStation's films, in place of the Japanese ones, which are part of the pictures.
 *
 * Where and when those stand was measured once (gone[], numbers only). There the letters are looked for in each picture as it is shown, and painted over with what is around them. The new
 * ones are drawn over the picture at the window's own resolution (port/host/video.c). What they say: the remake's text, read from the player's disc, with the official translation; else ours,
 * translated from the Japanese. The last lines of the last film are not among the remake's texts, only among its recordings: with the official translation what is said there,
 * written down by ear.
 *
 * Times are tenths of a second, places are dots of the film, which has 320 x 224. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "../host/type.h"
#include "text.h"
#include "saturn.h"

#define WIDE 320
#define HIGH 224

typedef struct { short from, until, x0, y0, x1, y1; } Gone;     /* x1 = 0: the whole picture is one color but for the letters */
/* how: 'c' = in the middle, the last line at y; 'l' = from x on, below the one before if that ends at the same time; 'r' = again and again across the whole picture, and dimmer; 'f' = grows out of the dark around x, y */
typedef struct { short from, until; char how; short x, y, file, first, last; const char *own; } Say;    /* file: of the remake's scenes, its lines from first to last; 0 = has none */

static const Gone title01_gone[] = {{800, 845, 40, 80, 282, 144}, {0}};
static const Say title01[] = {{808, 838, 'c', 0, 104, 0, 0, 0, "How can our sins ever be healed?"}, {0}};

static const Gone op01_gone[] = {{55, 87, 2, 190, 318, 222}, {111, 143, 2, 190, 318, 222}, {149, 181, 2, 190, 318, 222}, {205, 237, 2, 190, 318, 222}, {262, 294, 2, 190, 318, 222}, {0}};
static const Say op01[] = {
    {57, 85, 'c', 0, 196, 1590, 0, 0, "The EEG is showing violent activity!"},
    {113, 141, 'c', 0, 196, 1590, 1, 1, "Barbiturates, increased!"},
    {151, 179, 'c', 0, 196, 1590, 2, 2, "E4, T4: turning into multiple spike-and-waves."},
    {207, 235, 'c', 0, 196, 1590, 3, 3, "Showing the pattern on MRI."},
    {264, 292, 'c', 0, 196, 1590, 4, 4, "Receptor blocker, administered!"}, {0}};

static const Gone end01a_gone[] = {{19, 53, 80, 182, 240, 203}, {59, 254, 40, 182, 270, 203}, {259, 280, 70, 182, 250, 203}, {280, 321, 62, 172, 256, 212}, {321, 460, 30, 182, 290, 203}, {459, 503, 30, 172, 290, 212},
    {500, 531, 88, 182, 230, 203}, {539, 612, 50, 182, 268, 203}, {0}};
static const Say end01a[] = {
    {20, 51, 'c', 0, 187, 1633, 0, 0, "Receptor blocker, administered!"},
    {60, 80, 'c', 0, 187, 1633, 1, 1, "Prolactin in the blood is dropping!"},
    {80, 100, 'c', 0, 187, 1633, 2, 2, "Increasing the dose!"},
    {100, 130, 'c', 0, 187, 1633, 3, 3, "So this one is trash, too..."},
    {130, 160, 'c', 0, 187, 1633, 4, 4, "No, the ocular response is rising."},
    {160, 180, 'c', 0, 187, 1633, 5, 5, "Too fast!"},
    {180, 209, 'c', 0, 187, 1633, 6, 6, "GER into the ventricle, administered!"},
    {209, 229, 'c', 0, 187, 1633, 7, 7, "It's no good. On to the next one."},
    {229, 240, 'c', 0, 187, 1633, 8, 8, "No, wait."},
    {240, 253, 'c', 0, 187, 1633, 9, 9, "Ceruletide analogue, administered!"},
    {259, 279, 'c', 0, 187, 1633, 10, 10, "The movement is slowing. It can work."},
    {279, 319, 'c', 0, 187, 1633, 11, 11, "Won't something of the mission he simulated be left in him?"},
    {319, 347, 'c', 0, 187, 1633, 12, 12, "He'll think he had a prophetic dream."},
    {347, 380, 'c', 0, 187, 1633, 13, 13, "Will he move the way he did in the consciousness simulation?"},
    {380, 409, 'c', 0, 187, 1633, 14, 14, "Will the implanted memories get in the way?"},
    {409, 439, 'c', 0, 187, 1633, 15, 15, "Maybe we should inject CCK again."},
    {439, 461, 'c', 0, 187, 1633, 16, 16, "There is no need for that."},
    {461, 501, 'c', 0, 187, 1633, 17, 17, "It's a world that is hard to live in without at least a light Baroque."},
    {501, 529, 'c', 0, 187, 1633, 18, 18, "Besides, he is about to wake."},
    {540, 570, 'c', 0, 187, 1633, 19, 19, "Now, go wherever you like."},
    {570, 610, 'c', 0, 187, 1633, 20, 20, "From here on, you atone for your sin in reality."}, {0}};

static const Gone end01b_gone[] = {{19, 81, 80, 182, 240, 203}, {89, 261, 28, 182, 284, 203}, {269, 459, 20, 182, 300, 203}, {458, 512, 28, 172, 292, 212}, {509, 612, 50, 182, 268, 203}, {0}};
static const Say end01b[] = {
    {20, 40, 'c', 0, 187, 1634, 0, 0, "Receptor blocker, administered!"},
    {40, 60, 'c', 0, 187, 1634, 1, 1, "Prolactin in the blood is dropping!"},
    {60, 80, 'c', 0, 187, 1634, 2, 2, "Increasing the dose!"},
    {90, 120, 'c', 0, 187, 1634, 3, 3, "Did he die in the consciousness simulation...?"},
    {120, 150, 'c', 0, 187, 1634, 4, 4, "So this one is trash, too..."},
    {150, 170, 'c', 0, 187, 1634, 5, 5, "Too fast!"},
    {170, 199, 'c', 0, 187, 1634, 6, 6, "GER into the ventricle, administered!"},
    {199, 219, 'c', 0, 187, 1634, 7, 7, "It's no good. On to the next one."},
    {219, 239, 'c', 0, 187, 1634, 8, 8, "No, wait."},
    {239, 259, 'c', 0, 187, 1634, 9, 9, "Ceruletide analogue, administered!"},
    {270, 290, 'c', 0, 187, 1634, 10, 10, "The movement is slowing. It can work."},
    {290, 329, 'c', 0, 187, 1634, 11, 11, "But one who died in the consciousness simulation..."},
    {329, 362, 'c', 0, 187, 1634, 12, 12, "You never know."},
    {362, 401, 'c', 0, 187, 1634, 13, 13, "The future of the real world isn't fixed, after all."},
    {401, 432, 'c', 0, 187, 1634, 14, 14, "Shall I inject CCK again?"},
    {432, 460, 'c', 0, 187, 1634, 15, 15, "There is no need for that."},
    {460, 510, 'c', 0, 187, 1634, 16, 16, "It's a world that is hard to live in without at least a light Baroque."},
    {510, 540, 'c', 0, 187, 1634, 17, 17, "Besides, he is about to wake."},
    {540, 570, 'c', 0, 187, 1634, 18, 18, "Now, go wherever you like."},
    {570, 610, 'c', 0, 187, 1634, 19, 19, "From here on, you atone for your sin in reality."}, {0}};

static const Gone end02b1_gone[] = {{41, 81, 118, 182, 200, 203}, {129, 169, 108, 182, 210, 203}, {163, 199, 76, 31, 242, 52}, {201, 239, 82, 182, 236, 203}, {257, 274, 128, 182, 180, 203}, {298, 400, 28, 121, 260, 203}, {0}};
static const Say end02b1[] = {
    {43, 78, 'c', 0, 187, 1637, 0, 0, "I'm here."},
    {132, 166, 'c', 0, 187, 1637, 1, 1, "Which one dies?"},
    {166, 196, 'c', 0, 36, 1637, 2, 2, "I don't want to die..."},
    {203, 236, 'c', 0, 187, 1637, 3, 3, "Then I am the one who is killed."},
    {259, 271, 'c', 0, 187, 1637, 4, 4, "Brother!"},
    {300, 396, 'l', 32, 122, 1637, 5, 5, "Brother! I was the one who should have died!"},
    {320, 396, 'l', 32, 142, 1637, 6, 6, "I'll die in your place!"},
    {340, 396, 'l', 32, 162, 1637, 7, 7, "I die and you live!"},
    {360, 396, 'l', 32, 182, 1637, 8, 8, "I'll let you start over!"}, {0}};
static const Gone end02b2_gone[] = {{41, 81, 118, 182, 200, 203}, {129, 169, 108, 182, 210, 203}, {163, 199, 76, 31, 242, 52}, {201, 239, 82, 182, 236, 203}, {298, 400, 28, 121, 236, 203}, {0}};
static const Say end02b2[] = {
    {43, 78, 'c', 0, 187, 1638, 0, 0, "I'm here."},
    {132, 166, 'c', 0, 187, 1638, 1, 1, "Which one dies?"},
    {166, 196, 'c', 0, 36, 1638, 2, 2, "I don't want to die..."},
    {203, 236, 'c', 0, 187, 1638, 3, 3, "Then I am the one who is killed."},
    {300, 396, 'l', 32, 122, 1638, 4, 4, "I was the one who should have died!"},
    {325, 396, 'l', 32, 142, 1638, 5, 5, "I'll die in your place! I die, and you live!"},
    {355, 396, 'l', 32, 182, 1638, 7, 7, "You can start over!"}, {0}};

static const Gone end03a_gone[] = {{16, 48, 98, 20, 216, 42}, {54, 87, 56, 41, 262, 62}, {79, 119, 18, 178, 298, 200}, {125, 160, 94, 20, 224, 42}, {137, 187, 14, 178, 304, 205}, {166, 199, 134, 20, 184, 42}, {190, 251, 48, 163, 270, 206},
    {252, 288, 56, 20, 260, 42}, {287, 322, 128, 183, 192, 205}, {313, 348, 98, 20, 216, 42}, {350, 388, 20, 20, 296, 42}, {368, 418, 20, 163, 298, 205}, {394, 429, 80, 101, 238, 124}, {433, 468, 78, 101, 242, 124},
    {475, 512, 116, 101, 204, 124}, {0}};
static const Say end03a[] = {
    {17, 45, 'c', 0, 26, 1597, 0, 0, "I killed my brother."},
    {55, 85, 'c', 0, 46, 1597, 1, 2, "I killed you. I killed the world."},
    {82, 117, 'c', 0, 184, 1597, 3, 3, "Yes. But that is the only way to save the distorted world."},
    {127, 147, 'c', 0, 26, 1597, 4, 4, "That voice... the Archangel?"},
    {139, 185, 'c', 0, 188, 1597, 6, 6, "Bring me the Idea Sephirah of creation and preservation."},
    {169, 197, 'c', 0, 26, 1597, 8, 8, "Why?"},
    {193, 249, 'c', 0, 188, 1597, 9, 9, "So that you and I can create and preserve a new world."},
    {254, 286, 'c', 0, 26, 1597, 11, 11, "I don't want a new world."},
    {290, 318, 'c', 0, 188, 1597, 12, 12, "Impossible!"},
    {316, 346, 'c', 0, 26, 1597, 13, 13, "I don't want it like this."},
    {353, 386, 'c', 0, 26, 1597, 14, 14, "Can this Idea Sephirah start the world over?"},
    {371, 416, 'c', 0, 188, 1597, 15, 15, "Fool, you can't create a new world on your own!"},
    {397, 427, 'c', 0, 106, 1597, 16, 16, "It doesn't have to be a new world."},
    {436, 466, 'c', 0, 106, 1597, 17, 17, "Once more, I'll start over..."},
    {478, 508, 'c', 0, 106, 1597, 18, 18, "The world..."}, {0}};

static const Gone end03b_gone[] = {{23, 59, 82, 182, 236, 204}, {76, 109, 134, 181, 186, 203}, {126, 159, 134, 181, 186, 203},
    {158, 199, 10, 21, 310, 41}, {168, 209, 10, 39, 310, 59}, {178, 298, 10, 57, 310, 78}, {188, 229, 10, 75, 310, 95}, {198, 239, 10, 93, 310, 113}, {208, 299, 10, 110, 310, 132}, {218, 259, 10, 129, 310, 149},
    {228, 269, 10, 147, 310, 167}, {238, 299, 10, 165, 310, 186}, {248, 289, 10, 183, 310, 203},
    {313, 371, 26, 21, 190, 43}, {313, 371, 26, 41, 156, 63}, {320, 371, 26, 61, 296, 83}, {328, 371, 26, 81, 202, 103}, {340, 371, 26, 101, 300, 123},
    {360, 412, 52, 180, 268, 203}, {398, 438, 26, 101, 292, 123}, {430, 460, 26, 21, 242, 43}, {451, 489, 48, 181, 276, 203}, {478, 519, 38, 101, 280, 123}, {511, 552, 40, 181, 280, 203}, {554, 588, 40, 181, 246, 203},
    {592, 630, 54, 181, 268, 203}, {631, 673, 54, 181, 268, 203}, {669, 754, 24, 21, 162, 43}, {677, 754, 24, 41, 170, 63}, {687, 754, 24, 61, 252, 83}, {700, 754, 24, 81, 276, 103}, {0}};
static const Say end03b[] = {
    {25, 57, 'c', 0, 187, 1598, 0, 1, "No! Don't come, don't come."},
    {78, 107, 'c', 0, 186, 1598, 2, 2, "Help me."},
    {128, 157, 'c', 0, 186, 1598, 2, 2, "Help me."},
    {161, 197, 'r', 0, 24, 1598, 3, 3, "Don't go mad"},
    {171, 207, 'r', 0, 42, 1598, 3, 3, "Don't go mad"},
    {191, 227, 'r', 0, 78, 1598, 3, 3, "Don't go mad"},
    {201, 237, 'r', 0, 96, 1598, 3, 3, "Don't go mad"},
    {221, 257, 'r', 0, 132, 1598, 3, 3, "Don't go mad"},
    {231, 267, 'r', 0, 150, 1598, 3, 3, "Don't go mad"},
    {251, 287, 'r', 0, 186, 1598, 3, 3, "Don't go mad"},
    {185, 296, 'c', 0, 60, 1598, 4, 4, "If you are going mad, then I will go mad, too."},
    {215, 296, 'c', 1, 114, 1598, 5, 5, "You mean more to me than saving the world."},
    {245, 296, 'c', 1, 168, 1598, 7, 7, "To become one with you is the meaning of my birth."},
    {311, 367, 'l', 30, 24, 1598, 8, 8, "Won't you save the world?"},
    {316, 367, 'l', 30, 40, 1598, 9, 9, "While everyone in it suffers under the rule of their Baroques,"},
    {328, 367, 'l', 30, 72, 1598, 10, 10, "you, the root of it all, shut yourselves in"},
    {342, 367, 'l', 30, 104, 1598, 11, 11, "and leave the world to its madness?"},
    {368, 408, 'c', 0, 187, 1598, 12, 12, "Don't go mad, save the world, don't go mad"},
    {402, 434, 'c', 0, 122, 1598, 13, 13, "I don't care. You are dearer to me than the world."},
    {434, 456, 'l', 30, 24, 1598, 14, 14, "Do you mean to lead the world into emptiness?"},
    {456, 486, 'c', 0, 187, 1598, 15, 15, "Don't go mad. You must not go mad!"},
    {486, 517, 'c', 0, 107, 1598, 16, 16, "It's all right. I have chosen you."},
    {517, 549, 'c', 0, 187, 1598, 17, 17, "But I can't hold on to myself!"},
    {555, 586, 'c', 0, 187, 1598, 18, 18, "I'll drive you mad!"},
    {594, 627, 'c', 0, 187, 1598, 19, 19, "Give me back my pain, my suffering!"},
    {632, 666, 'c', 0, 187, 1598, 20, 20, "I need pain to control myself!"},
    {671, 750, 'l', 30, 24, 1598, 21, 21, "That's right. Get away from her!"},
    {685, 750, 'l', 30, 40, 1598, 22, 22, "God's pain was taken away and is being cultivated as Angelic Insects."},
    {715, 750, 'l', 30, 72, 1598, 23, 23, "Those who know no pain can't control themselves!"}, {0}};

static const Gone end04_gone[] = {{47, 80, 130, 181, 190, 203}, {89, 156, 26, 71, 128, 97}, {110, 156, 26, 99, 154, 125}, {130, 156, 26, 127, 128, 153}, {156, 162, 0, 0, 0, 0},
    {195, 236, 10, 21, 310, 41}, {205, 246, 10, 39, 310, 59}, {215, 366, 10, 57, 310, 78}, {225, 266, 10, 75, 310, 95}, {235, 276, 10, 93, 310, 113}, {245, 366, 10, 110, 310, 132}, {255, 296, 10, 129, 310, 149},
    {265, 306, 10, 147, 310, 167}, {275, 373, 10, 165, 310, 186}, {285, 326, 10, 183, 310, 203},
    {376, 519, 26, 21, 162, 43}, {396, 519, 26, 41, 156, 63}, {416, 519, 26, 61, 296, 83}, {436, 519, 26, 81, 202, 103}, {452, 519, 24, 101, 300, 123},
    {499, 544, 52, 180, 268, 203}, {540, 584, 34, 101, 288, 123}, {577, 660, 22, 21, 148, 43}, {613, 660, 22, 41, 172, 63}, {659, 703, 26, 101, 154, 123}, {698, 781, 26, 20, 136, 42}, {736, 781, 26, 41, 280, 63},
    {778, 860, 26, 81, 154, 103}, {797, 860, 26, 101, 154, 123}, {819, 860, 26, 121, 154, 143},
    {866, 1058, 28, 21, 90, 43}, {886, 1058, 28, 41, 232, 63}, {908, 1058, 28, 62, 116, 84}, {912, 1058, 28, 81, 270, 103}, {930, 1058, 28, 101, 270, 123}, {946, 1058, 28, 121, 144, 143},
    {1076, 1203, 26, 81, 154, 103}, {1116, 1203, 26, 101, 308, 123}, {1157, 1203, 26, 121, 154, 143}, {1227, 1284, 24, 19, 172, 44},
    {1287, 1405, 26, 81, 154, 103}, {1328, 1405, 26, 101, 154, 123}, {1366, 1405, 26, 121, 154, 143}, {1622, 1662, 100, 181, 220, 203}, {1656, 1696, 98, 181, 222, 203}, {1701, 2360, 0, 0, 0, 0}, {0}};
static const Say end04[] = {
    {49, 78, 'c', 0, 186, 1602, 0, 0, "Help me."},
    {93, 158, 'l', 30, 77, 1602, 3, 3, "<Pain>"},
    {113, 158, 'l', 30, 105, 1602, 2, 2, "<O wa a>"},
    {133, 158, 'l', 30, 133, 1602, 3, 3, "<Pain>"},
    {198, 234, 'r', 0, 24, 1602, 4, 4, "Don't go mad"},
    {208, 244, 'r', 0, 42, 1602, 4, 4, "Don't go mad"},
    {228, 264, 'r', 0, 78, 1602, 4, 4, "Don't go mad"},
    {238, 274, 'r', 0, 96, 1602, 4, 4, "Don't go mad"},
    {258, 294, 'r', 0, 132, 1602, 4, 4, "Don't go mad"},
    {268, 304, 'r', 0, 150, 1602, 4, 4, "Don't go mad"},
    {288, 324, 'r', 0, 186, 1602, 4, 4, "Don't go mad"},
    {221, 361, 'c', 0, 60, 1602, 5, 5, "If you are going mad, then I will go mad, too."},
    {251, 361, 'c', 1, 114, 1602, 6, 6, "You mean more to me than saving the world."},
    {281, 367, 'c', 1, 168, 1602, 7, 7, "To become one with you is the meaning of my birth."},
    {379, 515, 'l', 30, 24, 1602, 8, 8, "Won't you save the world?"},
    {405, 515, 'l', 30, 40, 1602, 9, 9, "While everyone in it suffers under the rule of their Baroques,"},
    {440, 515, 'l', 30, 72, 1602, 10, 10, "you, the root of it all, shut yourselves in"},
    {462, 515, 'l', 30, 104, 1602, 11, 11, "and leave the world to its madness?"},
    {502, 541, 'c', 0, 187, 1602, 12, 12, "Don't go mad, save the world, don't go mad"},
    {543, 580, 'c', 0, 122, 1602, 14, 14, "I don't care. You are dearer to me than the world."},
    {582, 657, 'l', 30, 24, 1602, 15, 15, "Set me free!"},
    {617, 657, 'l', 30, 44, 1602, 16, 16, "There is no talking to you!"},
    {662, 701, 'l', 30, 104, 1602, 2, 2, "<O wa a>"},
    {702, 778, 'l', 30, 24, 1602, 17, 17, "Can't you hear me?"},
    {739, 778, 'l', 30, 44, 1602, 18, 18, "Damn it, have the two of you become distorted?"},
    {781, 857, 'l', 30, 84, 1602, 2, 2, "<O wa a>"},
    {802, 857, 'l', 30, 104, 1602, 2, 2, "<O wa a>"},
    {824, 857, 'l', 30, 124, 1602, 2, 2, "<O wa a>"},
    {871, 1054, 'l', 30, 24, 1602, 20, 20, "Angelic Insects? Where did you get in from?"},
    {905, 1054, 'l', 30, 44, 1602, 21, 21, "You can't live outside of your tubes. Flying without losing your lives should be impossible."},
    {950, 1054, 'l', 30, 124, 1602, 23, 23, "What does this mean?"},
    {1080, 1200, 'l', 30, 84, 1602, 24, 24, "<O wa a>"},
    {1119, 1200, 'l', 30, 104, 1602, 25, 25, "<O wa a, the master of this house is ill>"},
    {1160, 1200, 'l', 30, 124, 1602, 26, 26, "<O wa a>"},
    {1230, 1281, 'l', 30, 24, 1602, 27, 27, "The pain is going back!"},
    {1290, 1400, 'l', 30, 84, 1602, 24, 24, "<O wa a>"},
    {1331, 1400, 'l', 30, 104, 1602, 24, 24, "<O wa a>"},
    {1369, 1400, 'l', 30, 124, 1602, 24, 24, "<O wa a>"},
    {1629, 1659, 'c', 0, 187, 1602, 28, 28, "The past comes back to life..."},
    {1661, 1692, 'c', 0, 187, 1602, 29, 29, "The pain has returned."},
    {1712, 1860, 'f', 138, 55, 0, 0, 0, "We are one, and yet not one."}, {1745, 1808, 'f', 160, 130, 0, 0, 0, "What will become of us?"}, {1790, 1876, 'f', 196, 92, 0, 0, 0, "Baroques are within all things."},
    {1830, 1935, 'f', 116, 167, 0, 0, 0, "Come, let us break through here."}, {1866, 1946, 'f', 158, 130, 0, 0, 0, "With the world still mad?"}, {1882, 1972, 'f', 204, 92, 0, 0, 0, "They exist in each of us."},
    {1914, 2040, 'f', 96, 55, 0, 0, 0, "I stay who I am."}, {1938, 2054, 'f', 122, 167, 0, 0, 0, "Still carrying that distortion."},
    {1980, 2106, 'f', 178, 92, 0, 0, 0, "Purifying the world was itself a distorted fantasy."}, {2010, 2090, 'f', 160, 130, 0, 0, 0, "Then what do we do?"}, {2046, 2088, 'f', 118, 55, 0, 0, 0, "The distorted, together."},
    {2096, 2186, 'f', 142, 55, 0, 0, 0, "Never turning our eyes from the distortion."}, {2100, 2212, 'f', 108, 167, 0, 0, 0, "We break through, here."}, {2132, 2272, 'f', 206, 92, 0, 0, 0, "Looking at each other."},
    {2142, 2272, 'f', 162, 130, 0, 0, 0, "But this is the world we brought forth."}, {2195, 2342, 'f', 70, 55, 0, 0, 0, "Steadily."}, {2256, 2342, 'f', 236, 92, 0, 0, 0, "That is why."}, {2264, 2342, 'f', 96, 167, 0, 0, 0, "Come, let's go."}, {0}};

/* The Saturn's films. Most are the same ones, with 16 dots more at each side (places are counted without those). These differ. */
static const Gone title01_saturn_gone[] = {{800, 845, 24, 80, 296, 144}, {0}};
static const Gone op01_saturn_gone[] = {{78, 113, 30, 182, 290, 203}, {118, 153, 30, 182, 290, 203}, {158, 192, 30, 182, 290, 203}, {187, 222, 30, 182, 290, 203}, {217, 255, 30, 182, 290, 203}, {0}};
static const Say op01_saturn[] = {
    {81, 111, 'c', 0, 187, 1590, 0, 0, "The EEG is showing violent activity!"},
    {121, 151, 'c', 0, 187, 1590, 1, 1, "Barbiturates, increased!"},
    {161, 189, 'c', 0, 187, 1590, 2, 2, "E4, T4: turning into multiple spike-and-waves."},
    {190, 219, 'c', 0, 187, 1590, 3, 3, "Showing the pattern on MRI."},
    {220, 252, 'c', 0, 187, 1590, 4, 4, "Receptor blocker, administered!"}, {0}};
static const Gone end03b_saturn_gone[] = {{3, 37, 82, 182, 236, 204}, {36, 64, 134, 181, 186, 203}, {66, 93, 134, 181, 186, 203},
    {91, 132, 2, 21, 318, 41}, {101, 142, 2, 39, 318, 59}, {111, 240, 2, 57, 318, 78}, {121, 162, 2, 75, 318, 95}, {131, 172, 2, 93, 318, 113}, {141, 240, 2, 110, 318, 132}, {151, 192, 2, 129, 318, 149},
    {161, 202, 2, 147, 318, 167}, {171, 240, 2, 165, 318, 186}, {181, 222, 2, 183, 318, 203},
    {242, 362, 10, 21, 190, 43}, {260, 362, 10, 41, 170, 63}, {278, 362, 10, 61, 306, 83}, {298, 362, 10, 81, 220, 103}, {316, 362, 10, 101, 306, 123},
    {360, 403, 44, 180, 272, 203}, {401, 443, 10, 101, 304, 124}, {433, 473, 14, 21, 244, 43}, {470, 514, 44, 181, 316, 203}, {511, 552, 30, 101, 288, 124},
    {552, 654, 30, 121, 292, 143}, {575, 654, 50, 141, 262, 163}, {590, 654, 50, 161, 310, 183}, {612, 654, 50, 181, 310, 203},
    {650, 783, 10, 21, 150, 43}, {670, 783, 10, 41, 180, 63}, {688, 783, 10, 61, 256, 83}, {706, 783, 10, 81, 284, 103}, {0}};
static const Say end03b_saturn[] = {
    {6, 34, 'c', 0, 187, 1598, 0, 1, "No! Don't come, don't come."},
    {40, 63, 'c', 0, 186, 1598, 2, 2, "Help me."},
    {69, 91, 'c', 0, 186, 1598, 2, 2, "Help me."},
    {94, 130, 'r', 0, 24, 1598, 3, 3, "Don't go mad"},
    {104, 140, 'r', 0, 42, 1598, 3, 3, "Don't go mad"},
    {124, 160, 'r', 0, 78, 1598, 3, 3, "Don't go mad"},
    {134, 170, 'r', 0, 96, 1598, 3, 3, "Don't go mad"},
    {154, 190, 'r', 0, 132, 1598, 3, 3, "Don't go mad"},
    {164, 200, 'r', 0, 150, 1598, 3, 3, "Don't go mad"},
    {184, 220, 'r', 0, 186, 1598, 3, 3, "Don't go mad"},
    {118, 237, 'c', 0, 60, 1598, 4, 4, "If you are going mad, then I will go mad, too."},
    {148, 237, 'c', 1, 114, 1598, 5, 5, "You mean more to me than saving the world."},
    {178, 237, 'c', 1, 168, 1598, 7, 7, "To become one with you is the meaning of my birth."},
    {246, 360, 'l', 30, 24, 1598, 8, 8, "Won't you save the world?"},
    {265, 360, 'l', 30, 40, 1598, 9, 9, "While everyone in it suffers under the rule of their Baroques,"},
    {302, 360, 'l', 30, 72, 1598, 10, 10, "you, the root of it all, shut yourselves in"},
    {320, 360, 'l', 30, 104, 1598, 11, 11, "and leave the world to its madness?"},
    {364, 401, 'c', 0, 187, 1598, 12, 12, "Don't go mad, save the world, don't go mad"},
    {404, 440, 'c', 0, 122, 1598, 13, 13, "I don't care. You are dearer to me than the world."},
    {437, 470, 'l', 30, 24, 1598, 14, 14, "Do you mean to lead the world into emptiness?"},
    {474, 511, 'c', 0, 187, 1598, 15, 15, "Don't go mad. You must not go mad!"},
    {515, 549, 'c', 0, 107, 1598, 16, 16, "It's all right. I have chosen you."},
    {556, 651, 'l', 30, 124, 1598, 17, 17, "But I can't hold on to myself!"},
    {579, 651, 'l', 30, 144, 1598, 18, 18, "I'll drive you mad!"},
    {594, 651, 'l', 30, 164, 1598, 19, 19, "Give me back my pain, my suffering!"},
    {616, 651, 'l', 30, 184, 1598, 20, 20, "I need pain to control myself!"},
    {655, 779, 'l', 30, 24, 1598, 21, 21, "That's right. Get away from her!"},
    {674, 779, 'l', 30, 40, 1598, 22, 22, "God's pain was taken away and is being cultivated as Angelic Insects."},
    {712, 779, 'l', 30, 72, 1598, 23, 23, "Those who know no pain can't control themselves!"}, {0}};

static const struct Film { const char *name; const Gone *gone; const Say *say; } films[] = {
    {"TITLE01", title01_gone, title01}, {"OP01", op01_gone, op01}, {"END01A", end01a_gone, end01a}, {"END01B", end01b_gone, end01b}, {"END02B1", end02b1_gone, end02b1}, {"END02B2", end02b2_gone, end02b2}, {"END03A", end03a_gone, end03a},
    {"END03B", end03b_gone, end03b}, {"END04", end04_gone, end04}};
static const struct Film saturn_films[] = {{"TITLE01", title01_saturn_gone, title01}, {"OP01", op01_saturn_gone, op01_saturn}, {"END03B", end03b_saturn_gone, end03b_saturn}};
static const struct Film *film;
static int wide_now = WIDE;                     /* how wide the film's picture is */
static double now;

/* Do these films get our lines? */
/* (The films of the disc with the English patch have large English letters over the Japanese ones. They stay as they are if there is no Japanese disc.) */
int film_words_wanted(void) { return settings.film_words && text_is_english() && dialogue_have(4); }

static const struct Film *film_find(const char *name, int saturn) {
    unsigned i;
    if (saturn ? saturn_patched() || !settings.film_words || !text_is_english() : !film_words_wanted()) {
        return 0;
    }
    for (i = 0; saturn && i < sizeof saturn_films / sizeof *saturn_films; i++) {
        if (!strcmp(saturn_films[i].name, name)) {
            return &saturn_films[i];
        }
    }
    for (i = 0; i < sizeof films / sizeof *films; i++) {
        if (!strcmp(films[i].name, name)) {
            return &films[i];
        }
    }
    return 0;
}

int film_words_has(const char *name, int saturn) { return film_find(name, saturn) != 0; }

void film_words_begin(const char *name, int saturn) {
    film = film_find(name, saturn);
    now = 0;
    wide_now = saturn ? 352 : WIDE;
}

void film_words_at(double seconds) { now = seconds * 10; }
void film_words_end(void) { film = 0; }
int film_words_run(void) { return film != 0; }

/* ---- the Japanese letters go ---- */

static int least(const unsigned char *d) { return d[0] < d[1] ? d[0] < d[2] ? d[0] : d[2] : d[1] < d[2] ? d[1] : d[2]; }
static int most(const unsigned char *d) { return d[0] > d[1] ? d[0] > d[2] ? d[0] : d[2] : d[1] > d[2] ? d[1] : d[2]; }

#define DOT(x, y) (picture + ((y) * wide + (x)) * 4)
static void letters_find(const unsigned char *picture, int wide, const Gone *g, int fades, unsigned char letter[HIGH][WIDE]) {
    static unsigned char dark[HIGH][WIDE], first[HIGH][WIDE];
    int x, y, a, b;
    /* letters are bright, without color, and have a dark edge */
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            int v = 255;
            for (a = -3; a < 4; a++) {
                int n = x + a < g->x0 || x + a >= g->x1 ? 255 : least(DOT(x + a, y));
                v = n < v ? n : v;
            }
            dark[y][x] = v;
        }
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            int v = 255, is = least(DOT(x, y));
            for (a = -3; a < 4; a++) {
                int n = y + a < g->y0 || y + a >= g->y1 ? 255 : dark[y + a][x];
                v = n < v ? n : v;
            }
            first[y][x] = is - v > (fades || v < 26 ? 4 : 18) && is > 15 && most(DOT(x, y)) - is < 60;
        }
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            letter[y][x] = 0;
            for (a = -3; a < 4 && !letter[y][x]; a++) {
                for (b = -3; b < 4; b++) {
                    if (y + a >= g->y0 && y + a < g->y1 && x + b >= g->x0 && x + b < g->x1 && first[y + a][x + b]) {
                        letter[y][x] = 1;
                        break;
                    }
                }
            }
        }
    }
}

static const unsigned char *behind;             /* the picture of the film with the fans' subtitles, or 0 */
static unsigned char english[HIGH][WIDE];       /* where their letters are */
static double english_at;
void film_words_behind(const unsigned char *picture) {
    behind = picture;
    english_at = -1;
}

static int far_apart(const unsigned char *a, const unsigned char *b) {
    int k, most = 0;
    for (k = 0; k < 3; k++) {
        most = abs(a[k] - b[k]) > most ? abs(a[k] - b[k]) : most;
    }
    return most;
}

/* With the other film: what looks the same there is no letter, and what is free of letters there is taken from it. */
static void letters_look(unsigned char *picture, int wide, const Gone *g, unsigned char letter[HIGH][WIDE]) {
    static unsigned char apart[HIGH][WIDE], taken[HIGH][WIDE];
    static const Gone all = {0, 0, 0, 0, WIDE, HIGH};
    const unsigned char *other = behind + ((240 - HIGH) / 2 * wide + (wide - WIDE) / 2) * 4;
    int x, y, a, b;
    if (english_at != now) {
        letters_find(other, wide, &all, 0, english);
        english_at = now;
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            apart[y][x] = far_apart(DOT(x, y), other + (y * wide + x) * 4) > 14;
        }
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            int near = 0;
            for (a = -2; a < 3 && letter[y][x]; a++) {
                for (b = -2; b < 3; b++) {
                    near |= y + a >= g->y0 && y + a < g->y1 && x + b >= g->x0 && x + b < g->x1 && apart[y + a][x + b];
                }
            }
            taken[y][x] = near && !english[y][x];
            letter[y][x] = near && english[y][x];
        }
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            if (taken[y][x]) {
                memcpy(DOT(x, y), other + (y * wide + x) * 4, 3);
            }
        }
    }
}

static void letters_go(unsigned char *picture, int wide, const Gone *g) {
    static unsigned char letter[HIGH][WIDE], fill[HIGH][WIDE][3];
    static const signed char ways[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    int x, y, a, b, k, w, fades = now < g->from + 3 || now > g->until - 5;        /* they are faint then */
    letters_find(picture, wide, g, fades, letter);
    if (behind) {
        letters_look(picture, wide, g, letter);
    }
#define IS_LETTER(x, y) ((x) >= g->x0 && (x) < g->x1 && (y) >= g->y0 && (y) < g->y1 && letter[y][x])
    /* each of their dots from the nearest ones around them in eight directions, the nearer the more */
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            float sum[3] = {0}, all = 0;
            if (!letter[y][x]) {
                continue;
            }
            for (w = 0; w < 8; w++) {
                int u = x, v = y, far = 0;
                do {
                    u += ways[w][0];
                    v += ways[w][1];
                    far++;
                } while (IS_LETTER(u, v) && far < 60);
                if (u >= 0 && u < WIDE && v >= 0 && v < HIGH && far < 60) {
                    float much = 1.0f / (far * far * (w < 4 ? 1 : 2));
                    for (k = 0; k < 3; k++) {
                        sum[k] += DOT(u, v)[k] * much;
                    }
                    all += much;
                }
            }
            for (k = 0; k < 3; k++) {
                fill[y][x][k] = all > 0 ? (unsigned char)(sum[k] / all) : DOT(x, y)[k];
            }
        }
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            if (letter[y][x]) {
                memcpy(DOT(x, y), fill[y][x], 3);
            }
        }
    }
    for (y = g->y0; y < g->y1; y++) {           /* and soft, so that no lines are to be seen */
        for (x = g->x0; x < g->x1; x++) {
            int sum[3] = {0}, all = 0;
            for (a = -1; a < 2 && letter[y][x]; a++) {
                for (b = -1; b < 2; b++) {
                    if (x + b >= 0 && x + b < WIDE && y + a >= 0 && y + a < HIGH) {
                        int much = (2 - abs(a)) * (2 - abs(b));
                        for (k = 0; k < 3; k++) {
                            sum[k] += DOT(x + b, y + a)[k] * much;
                        }
                        all += much;
                    }
                }
            }
            for (k = 0; k < 3 && all; k++) {
                fill[y][x][k] = sum[k] / all;
            }
        }
    }
    for (y = g->y0; y < g->y1; y++) {
        for (x = g->x0; x < g->x1; x++) {
            if (letter[y][x]) {
                memcpy(DOT(x, y), fill[y][x], 3);
            }
        }
    }
}

static void clean(unsigned char *picture, int wide) {
    const Gone *g;
    for (g = film->gone; g->until; g++) {
        if (now < g->from - 2 || now >= g->until + (g->x1 ? 7 : 0)) {      /* (they fade away slowly) */
            continue;
        }
        if (g->x1) {
            Gone all = *g;
            if (wide_now > WIDE) {              /* the Saturn's letters are a little larger, and begin farther to the left */
                all.x0 = all.x0 < 16 ? 0 : all.x0 - 16;
                all.x1 = all.x1 > WIDE - 9 ? WIDE : all.x1 + 9;
            }
            letters_go(picture, wide, &all);
        } else {
            int x, y;
            unsigned char all[4];
            memcpy(all, DOT(2, 2), 4);
            for (y = 0; y < HIGH; y++) {
                for (x = (WIDE - wide_now) / 2; x < (WIDE + wide_now) / 2; x++) {
                    memcpy(DOT(x, y), all, 4);
                }
            }
        }
    }
}

/* picture: what is shown now, RGBA, with the film in its middle */
void film_words_clean(unsigned char *picture, int wide, int high) {
    static unsigned char *is, *was;
    static double when;
    int all_size = wide * high * 4;
    if (!film || wide < WIDE || high < HIGH || wide > 640 || high > 512) {
        return;
    }
    if (!is) {
        is = calloc(2, 640 * 512 * 4);
        was = is + 640 * 512 * 4;
    }
    if (when == now && !memcmp(was, picture, all_size)) {       /* the window shows it more than once */
        memcpy(picture, is, all_size);
        return;
    }
    when = now;
    memcpy(was, picture, all_size);
    clean(picture + ((high - HIGH) / 2 * wide + (wide - WIDE) / 2) * 4, wide);
    memcpy(is, picture, all_size);
}

/* ---- ours come ---- */

#define SIZE 1.1f                               /* of the settings menu's letters: 17 dots high */
#define LINE 17

/* What the remake's voices say in the last lines of END04, by when ours begin. */
static const struct { short from; const char *text; } by_ear[] = {
    {1712, "We are one, yet we are separate..."},
    {1745, "What will happen to us?"},
    {1790, "Baroques are within everyone..."},
    {1830, "Now, let us break through here."},
    {1866, "Leaving the world in lunacy?"},
    {1882, "Existing inside each and everyone..."},
    {1914, "I am still me..."},
    {1938, "Carrying that distortion with us..."},
    {1980, "The purification of the world is a twisted fantasy in and of itself."},
    {2010, "Then what do we do?"},
    {2046, "Twisted ones, together..."},
    {2096, "Without turning our eyes away from the distortion..."},
    {2100, "From here we shall break free."},
    {2132, "Gazing at each other."},
    {2142, "But this is the world we created."},
    {2195, "Steadfastly."},
    {2256, "That is why."},
    {2264, "Now, let us go."},
};
static const char *heard(const Say *s) {
    unsigned i;
    for (i = 0; i < sizeof by_ear / sizeof *by_ear; i++) {
        if (by_ear[i].from == s->from) {
            return by_ear[i].text;
        }
    }
    return s->own;
}

static const char *what_is_said(const Say *s) {
    static const Say *is[128];
    static char *said[128];
    int n = (int)(s - film->say);
    if (settings.dialogue == 2 && s->how == 'f' && dialogue_have(2)) {
        return heard(s);
    }
    if (settings.dialogue != 2 || !s->file || !dialogue_have(2) || n >= 128) {
        return s->own;
    }
    if (is[n] != s) {
        free(said[n]);
        said[n] = dialogue_scene(s->file, s->first, s->last);
        is[n] = s;
    }
    return said[n] && *said[n] ? said[n] : s->own;
}

/* Breaks it into lines; returns how many. */
static int lay_out(const char *say, float room, char lines[6][160]) {
    int n = 0;
    char one[160] = "";
    room /= SIZE;
    while (*say && n < 6) {
        size_t word = strcspn(say, " |");
        char with[160];
        SDL_snprintf(with, sizeof with, "%s%s%.*s", one, *one ? " " : "", (int)word, say);
        if (*one && type_wide(with) > room) {
            SDL_strlcpy(lines[n++], one, 160);
            SDL_snprintf(with, sizeof with, "%.*s", (int)word, say);
        }
        SDL_strlcpy(one, with, sizeof one);
        say += word;
        say += *say != 0;
    }
    if (*one && n < 6) {
        SDL_strlcpy(lines[n++], one, 160);
    }
    if (n == 2 && type_wide(lines[1]) < type_wide(lines[0]) * 0.45f) {      /* two lines of about the same length look better than a long one and a word */
        char all[330], *middle = all, *p;
        float whole;
        SDL_snprintf(all, sizeof all, "%s %s", lines[0], lines[1]);
        whole = type_wide(all);
        for (p = all; *p; p++) {
            if (*p == ' ') {
                *p = 0;
                if (type_wide(all) <= whole * 0.56f) {
                    middle = p;
                }
                *p = ' ';
            }
        }
        if (middle > all && whole * 0.56f <= room) {
            *middle = 0;
            SDL_strlcpy(lines[0], all, 160);
            SDL_strlcpy(lines[1], middle + 1, 160);
        }
    }
    return n;
}

static void draw(SDL_Renderer *to, const float at[4], float x, float y, float size, const char *say, float bright) {
    static const signed char around[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    float unit = at[3] / 240, scale = unit * size, left = at[0] + at[2] / 2 + (x - WIDE / 2) * at[2] / 320, top = at[1] + at[3] / 2 + (y - HIGH / 2) * unit, edge = unit * 0.9f;
    unsigned alpha = (unsigned)(255 * bright);
    int i;
    edge = edge < 1 ? 1 : edge;
    for (i = 0; i < 8; i++) {
        type_draw(to, left + around[i][0] * edge, top + around[i][1] * edge, scale, say, 0x000000 << 8 | alpha * 3 / 4);
    }
    type_draw(to, left, top, scale, say, 0xffffff00 | alpha);
}

/* What there is to be seen changes: the same number = the same picture as the last time. */
unsigned film_words_state(void) {
    unsigned n = 0;
    const Say *s;
    if (!film) {
        return 0;
    }
    for (s = film->say; s->until; s++) {
        if (now >= s->from && now < s->until) {
            int in = (int)(now - s->from), out = (int)(s->until - now);
            n = n * 31 + (unsigned)(s - film->say) * 97 + (s->how == 'f' ? (unsigned)(now * 1.5) : (in < 3 ? in + 1 : 0) + (out < 3 ? out + 7 : 0)) + 1;
        }
    }
    return n;
}

/* at: where the film is in the window: left, top, width, height */
void film_words_draw(SDL_Renderer *to, const float at[4]) {
    const Say *s, *before = 0;
    float below = 0;
    char lines[6][160];
    int i, n;
    for (s = film ? film->say : 0; s && s->until; s++) {
        float bright, in = (float)(now - s->from), out = (float)(s->until - now);
        if (in < 0 || out <= 0) {
            continue;
        }
        if (s->how == 'f') {
            float grown = in / (s->until - s->from), size = 0.72f + 0.45f * grown;
            size = floorf(size * 40) / 40;
            bright = in < 16 ? in / 16 : out < 16 ? out / 16 : 1;
            {
                const char *is = what_is_said(s);
                float wide = type_wide(is) * size, x = s->x + (s->x - 160) * 0.2f * (grown - 0.5f) - wide / 2;
                x = x + wide > WIDE - 6 ? WIDE - 6 - wide : x;      /* a long one stays in the picture */
                draw(to, at, x < 6 ? 6 : x, s->y - 8 * size, size, is, bright * 0.9f);
            }
            continue;
        }
        bright = in < 3 ? (in + 1) / 4 : out < 3 ? out / 3 : 1;
        if (s->how == 'r') {
            char all[400] = "", one[160];
            const char *is = what_is_said(s);
            SDL_strlcpy(one, is + (*is == '<'), sizeof one);
            one[strcspn(one, ">")] = 0;
            while (type_wide(all) * SIZE < 330 && strlen(all) + strlen(one) + 4 < sizeof all && *one) {
                strcat(strcat(all, one), "   ");
            }
            SDL_SetRenderClipRect(to, &(SDL_Rect){(int)at[0], (int)at[1], (int)at[2], (int)at[3]});
            draw(to, at, 14 - (s->y * 7) % 40, s->y, SIZE, all, bright * 0.6f);
            SDL_SetRenderClipRect(to, 0);
            continue;
        }
        n = lay_out(what_is_said(s), s->how == 'l' ? WIDE - s->x - 10 : 304, lines);
        if (s->how == 'l') {
            float y = before && before->until == s->until ? below : s->y;
            for (i = 0; i < n; i++) {
                draw(to, at, s->x, y + i * LINE, SIZE, lines[i], bright);
            }
            below = y + n * LINE;
            before = s;
        } else {
            float y = s->y < 80 ? s->y : s->y - (n - 1) * LINE;
            for (i = 0; i < n; i++) {
                draw(to, at, 160 - type_wide(lines[i]) * SIZE / 2, y + i * LINE, SIZE, lines[i], bright);
            }
        }
    }
}
