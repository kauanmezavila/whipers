#include "raylib.h"
#include "dialogue.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SayMessage
{
    struct SayMessage *next;
    char text[];
} SayMessage;

static SayMessage *queueHead;
static SayMessage *queueTail;
static SayMessage *activeMessage;
static double activeUntil;

#define SAY_DISPLAY_SECONDS 5.0

static void CopyString(char *destination, size_t capacity, const char *source)
{
    if (capacity == 0)
        return;
    snprintf(destination, capacity, "%s", source);
}

static void AppendLine(char *output, size_t capacity, size_t *length,
                       const char *line)
{
    size_t lineLength = strlen(line);
    if (*length > 0 && *length + 1 < capacity)
        output[(*length)++] = '\n';

    size_t available = capacity - *length - 1;
    if (lineLength > available)
        lineLength = available;
    memcpy(output + *length, line, lineLength);
    *length += lineLength;
    output[*length] = '\0';
}

void say(const char *text)
{
    if (text == NULL || text[0] == '\0')
        return;

    size_t textLength = strlen(text);
    SayMessage *message = malloc(sizeof(*message) + textLength + 1);
    if (message == NULL)
        return;

    message->next = NULL;
    memcpy(message->text, text, textLength + 1);

    if (queueTail != NULL)
        queueTail->next = message;
    else
        queueHead = message;
    queueTail = message;
}

void DrawSay(void)
{
    double now = GetTime();
    if (activeMessage != NULL && now >= activeUntil)
    {
        free(activeMessage);
        activeMessage = NULL;
    }

    if (activeMessage == NULL && queueHead != NULL)
    {
        activeMessage = queueHead;
        queueHead = queueHead->next;
        if (queueHead == NULL)
            queueTail = NULL;
        activeUntil = now + SAY_DISPLAY_SECONDS;
    }

    if (activeMessage == NULL)
        return;

    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const int fontSize = (screenWidth < 900) ? 18 : 22;
    const float maxTextWidth = screenWidth * 0.88f;

    char wrapped[1024] = {0};
    char line[512] = {0};
    char word[512] = {0};
    size_t outputLength = 0;
    size_t lineLength = 0;
    const char *cursor = activeMessage->text;

    while (*cursor != '\0' && outputLength + 2 < sizeof(wrapped))
    {
        while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r')
            cursor++;

        if (*cursor == '\n')
        {
            if (lineLength > 0)
            {
                AppendLine(wrapped, sizeof(wrapped), &outputLength, line);
                line[0] = '\0';
                lineLength = 0;
            }
            cursor++;
            continue;
        }
        if (*cursor == '\0')
            break;

        size_t wordLength = 0;
        while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t' &&
               *cursor != '\r' && *cursor != '\n' && wordLength + 1 < sizeof(word))
            word[wordLength++] = *cursor++;
        word[wordLength] = '\0';
        if (wordLength == 0)
            continue;

        char candidate[1024];
        if (lineLength > 0)
            snprintf(candidate, sizeof(candidate), "%s %s", line, word);
        else
            CopyString(candidate, sizeof(candidate), word);

        if (lineLength > 0 && MeasureText(candidate, fontSize) > (int)maxTextWidth)
        {
            AppendLine(wrapped, sizeof(wrapped), &outputLength, line);
            CopyString(line, sizeof(line), word);
            lineLength = strlen(line);
        }
        else
        {
            CopyString(line, sizeof(line), candidate);
            lineLength = strlen(line);
        }
    }
    if (lineLength > 0)
        AppendLine(wrapped, sizeof(wrapped), &outputLength, line);

    int lineCount = 1;
    for (size_t i = 0; i < outputLength; i++)
        if (wrapped[i] == '\n')
            lineCount++;

    const float lineHeight = (float)fontSize + 7.0f;
    const int textHeight = (int)(lineCount * lineHeight);
    const int y = screenHeight - textHeight - (int)(screenHeight * 0.08f);

    const char *lineStart = wrapped;
    for (int lineIndex = 0; lineIndex < lineCount; lineIndex++)
    {
        const char *lineEnd = strchr(lineStart, '\n');
        size_t currentLineLength = lineEnd != NULL
                                       ? (size_t)(lineEnd - lineStart)
                                       : strlen(lineStart);
        char currentLine[1024];
        if (currentLineLength >= sizeof(currentLine))
            currentLineLength = sizeof(currentLine) - 1;
        memcpy(currentLine, lineStart, currentLineLength);
        currentLine[currentLineLength] = '\0';

        int x = (screenWidth - MeasureText(currentLine, fontSize)) / 2;
        DrawText(currentLine, x, y + (int)(lineIndex * lineHeight),
                 fontSize, (Color){245, 242, 232, 255});
        if (lineEnd == NULL)
            break;
        lineStart = lineEnd + 1;
    }
}

void ClearSayQueue(void)
{
    free(activeMessage);
    activeMessage = NULL;

    SayMessage *message = queueHead;
    while (message != NULL)
    {
        SayMessage *next = message->next;
        free(message);
        message = next;
    }

    queueHead = NULL;
    queueTail = NULL;
    activeUntil = 0.0;
}
