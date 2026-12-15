/*
 * ChordTableEditor.h - window for editing the chord table
 *
 * Copyright (c) 2016-2026 Riki Sluga <rikislav/at/gmail.com>
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#ifndef LMMS_GUI_CHORD_TABLE_EDITOR_H
#define LMMS_GUI_CHORD_TABLE_EDITOR_H

#include <memory>
#include <set>
#include <vector>

#include <QDomDocument>
#include <QPointer>
#include <QWidget>

#include "ComboBoxModel.h"

class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QTimer;

namespace lmms
{

class ChordNote;
class InstrumentTrack;

namespace gui
{

class ChordTableEditor : public QWidget
{
	Q_OBJECT
public:
	ChordTableEditor();
	~ChordTableEditor() override;

	//! Opens the window with the given chord selected.
	//! \param track instrument for the Play buttons
	void showChord(int index, InstrumentTrack* track = nullptr);

	QSize sizeHint() const override { return QSize(640, 500); }

protected:
	void showEvent(QShowEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private slots:
	void clearNotes();
	void updateForm();
	void updateChords(int removedChord);
	void updateChordName(int index);

	void openFile();
	void saveFile();
	void resetTable();
	void addChord();
	void cloneChord();
	void removeChord();
	void removeNote(int index);

	void setLearning(bool on);
	void undoLearn();

	//! Enter in the name field: the chord as it is now becomes a new chord with that name,
	//! and the selected one goes back to how it was when it was selected
	void addChordWithName();
	void renameSelectedChord();

	//! Starts playing the chord as an arpeggio or stacked, or stops
	void play(bool on, bool arpeggio);
	//! While playing, makes the changes heard: the chord is replaced, and a stacked chord started again
	void refreshPreview();

private:
	class MidiListener;

	QWidget* createNoteWidget(ChordNote* note, int index);
	bool confirm(const QString& title, const QString& text);
	QString presetDir() const;

	//! Called in the GUI thread for each key pressed or released on a MIDI keyboard
	void learnKey(int key, bool pressed);
	void finishLearning();
	void clearUndo();
	QString learnedKeyNames() const;

	//! Remembers the selected chord as it is now, to put it back after "save as new chord"
	void rememberOriginal();
	bool differsFromOriginal() const;

	//! The instrument track the Play button uses, or nullptr if the song has none
	InstrumentTrack* previewTrack() const;
	void updatePreviewLabel();
	void clearPreviewChord(InstrumentTrack* track);
	//! Makes the window taller if the notes do not fit, as far as the workspace allows
	void fitNotesHeight();

	ComboBoxModel m_chordModel;
	QLineEdit* m_nameEdit;
	QPushButton* m_removeChordButton;
	QScrollArea* m_scrollArea;
	QWidget* m_notesWidget;
	QHBoxLayout* m_notesLayout;

	QPushButton* m_learnButton;
	QPushButton* m_undoLearnButton;
	QLabel* m_learnStatus;
	//! Created when first needed, as it opens a MIDI input
	std::unique_ptr<MidiListener> m_midiListener;
	std::set<int> m_heldKeys;
	std::vector<int> m_learnedKeys;   //!< in the order they were first pressed
	bool m_changingChord = false;     //!< the table is changed by learning or its undo

	int m_originalChord = -1;         //!< chord of m_originalDocument, or -1
	QDomDocument m_originalDocument;
	int m_freshChord = -1;            //!< just made by "New chord" or "Clone chord": the name field renames it
	bool m_editingSelected = false;   //!< the table is changed by editing the notes of the selected chord

	int m_undoChord = -1;             //!< chord that "Undo learn" puts back, or -1
	QDomDocument m_undoDocument;
	QDomElement m_undoElement;

	QPushButton* m_playChordButton;
	QPushButton* m_playArpeggioButton;
	QLabel* m_previewLabel;
	QPointer<InstrumentTrack> m_previewTrack;   //!< set by the Edit buttons of an instrument's chord tab
	QPointer<InstrumentTrack> m_playingTrack;   //!< while the Play button is on
	bool m_playingArpeggio = false;
	QTimer* m_previewRefreshTimer;              //!< collects quick changes, such as turning a knob
	QPointer<InstrumentTrack> m_previewedTrack; //!< last track given a preview chord
	int m_previewGeneration = 0;
};

} // namespace gui

} // namespace lmms

#endif // LMMS_GUI_CHORD_TABLE_EDITOR_H
