#pragma once

#include "game/questlog.h"

// Text of a topic: the last entry is on top, like the last topic in the list.
inline std::string journalText(const std::vector<std::string>& entry) {
  std::string text;
  for(size_t i=entry.size(); i>0; --i) {
    text += entry[i-1];
    if(i>1)
      text += "\n---\n";
    }
  return text;
  }

// The journal presents each section newest first. A topic can move while the
// list is open, so a row number or a pointer into the vector is not an identity.
struct JournalSelection {
  std::string topic;
  int32_t     row = 0;

  const QuestLog::Quest* resolve(const QuestLog& log, auto matches, int direction = 0) {
    const QuestLog::Quest* first = nullptr;
    const QuestLog::Quest* previous = nullptr;
    const QuestLog::Quest* selected = nullptr;
    int32_t index = 0;
    for(size_t i=log.questCount(); i>0; --i) {
      auto& q = log.quest(i-1);
      if(!matches(q))
        continue;
      if(first==nullptr)
        first = &q;
      if(selected!=nullptr) {
        selected = &q;
        row = index;
        break;
        }
      if(q.name==topic || (topic.empty() && index==0)) {
        selected = &q;
        row = index;
        if(direction<0 && previous!=nullptr) {
          selected = previous;
          --row;
          }
        if(direction<=0)
          break;
        }
      previous = &q;
      ++index;
      }
    if(selected==nullptr) {
      selected = first;
      row = 0;
      }
    if(selected!=nullptr)
      topic = selected->name;
    else
      topic.clear();
    return selected;
    }
  };
