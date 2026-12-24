/**
 * @file StoryTexts.h
 * @brief The words of the rivals' stories: for each of the sixteen a title, five chapters, greetings before a round and
 *        lines after it, German and English. What is told when: Story.h.
 *
 * Marks in the lines after a round: `{m}` is how it ended ("Du warst drei Schläge besser" / "You beat me by three strokes",
 * in match play "Du hast 3 & 2 gewonnen"), `{b}` the player's birdies ("zwei Birdies" / "two birdies").
 *
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

constexpr int StorySteps = 5;       ///< chapters of a story
constexpr int StoryGreetings = 3;   ///< greetings: the first meeting, then two that take turns

/** @brief A text in both languages. */
struct StoryLineS
{
    const char *m_de = "";   ///< German
    const char *m_en = "";   ///< English

    /** @return the text in the language that is set */
    const char *text() const;
};

/** @brief Everything one rival has to say. */
struct RivalStoryS
{
    const char *m_id;                         ///< the rival (RivalS::m_id)
    const char *m_friend;                     ///< the rival they get on with best (its id)
    StoryLineS  m_title;                      ///< the story's title
    StoryLineS  m_step[StorySteps];           ///< the chapters, two or three sentences each
    StoryLineS  m_greeting[StoryGreetings];   ///< before a round
    StoryLineS  m_beaten;                     ///< after it: the player was better (`{m}`)
    StoryLineS  m_even;                       ///< ... both the same
    StoryLineS  m_better;                     ///< ... the rival was better (`{m}`)
    StoryLineS  m_birdies;                    ///< ... the player had birdies (`{b}`)
    StoryLineS  m_cup;                        ///< ... the player won the whole tournament
};

/** @return how many stories there are */
int storyTextCount();

/**
 * @param[in] i  0 .. storyTextCount() - 1 (clamped)
 * @return a story
 */
const RivalStoryS &storyText( int i );

/**
 * @param[in] id  a rival's id
 * @return their story, or nullptr
 */
const RivalStoryS *storyTextOf( const char *id );

}   // namespace evergreen
