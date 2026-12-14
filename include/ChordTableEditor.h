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

#include <QWidget>

#include "ComboBoxModel.h"

class QHBoxLayout;
class QLineEdit;
class QPushButton;

namespace lmms
{

class ChordNote;

namespace gui
{

class ChordTableEditor : public QWidget
{
	Q_OBJECT
public:
	ChordTableEditor();

	//! Opens the window with the given chord selected
	void showChord(int index);

	QSize sizeHint() const override { return QSize(640, 460); }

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

private:
	QWidget* createNoteWidget(ChordNote* note, int index);
	bool confirm(const QString& title, const QString& text);
	QString presetDir() const;

	ComboBoxModel m_chordModel;
	QLineEdit* m_nameEdit;
	QPushButton* m_removeChordButton;
	QWidget* m_notesWidget;
	QHBoxLayout* m_notesLayout;
};

} // namespace gui

} // namespace lmms

#endif // LMMS_GUI_CHORD_TABLE_EDITOR_H
