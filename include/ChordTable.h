/*
 * ChordTable.h - editable table of the chords and scales used by note
 *                stacking, the arpeggiator and the piano roll
 *
 * Copyright (c) 2004-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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

#ifndef LMMS_CHORD_TABLE_H
#define LMMS_CHORD_TABLE_H

#include <memory>
#include <vector>

#include "AutomatableModel.h"
#include "LmmsTypes.h"
#include "SerializingObject.h"

namespace lmms
{

class Chord;
class ComboBoxModel;

//! One note of a chord. All its settings can be automated.
class LMMS_EXPORT ChordNote : public Model
{
	Q_OBJECT
public:
	//! Largest distance from the base note, in semitones
	static constexpr int MaxKeyDistance = 30;

	explicit ChordNote(Chord* parent);

	void copyFrom(const ChordNote& other);
	void saveSettings(QDomDocument& doc, QDomElement& element);
	void loadSettings(const QDomElement& element);

	struct Result
	{
		int key;
		volume_t volume;
		panning_t panning;
	};

	//! Returns what has to be played for this note when the given base note is played.
	//! The key may be outside of the valid range.
	Result applyTo(int baseKey, volume_t baseVolume, panning_t basePanning) const;

	//! Returns the length relative to that of the other notes, 1 is unchanged
	float lengthFactor() const { return m_bareModel.value() ? 1.f : m_lengthModel.value() / 100.f; }

	IntModel m_keyModel;         //!< distance from the base note in semitones
	FloatModel m_volumeModel;    //!< percentage of the base note's volume
	FloatModel m_panningModel;   //!< added to the base note's panning
	FloatModel m_lengthModel;    //!< percentage of the normal length
	BoolModel m_activeModel;     //!< if off, the note is left out, as if it was not in the chord
	BoolModel m_silencedModel;   //!< if on, the note takes its place but is not heard
	BoolModel m_randomModel;     //!< if on, key and panning are random, between minus and plus their value
	BoolModel m_bareModel;       //!< if on, only the key is used
};


class LMMS_EXPORT Chord : public Model
{
	Q_OBJECT
public:
	Chord(Model* parent, const QString& name);

	const QString& getName() const { return m_name; }

	int size() const { return static_cast<int>(m_notes.size()); }
	bool isEmpty() const { return m_notes.empty(); }
	bool isScale() const { return size() > 6; }

	ChordNote* note(int index) const { return m_notes[index].get(); }
	//! Distance from the base note in semitones
	int operator[](int index) const { return m_notes[index]->m_keyModel.value(); }

	//! Number of notes which are not switched off
	int activeSize() const;
	//! Returns the nth note which is not switched off or nullptr
	const ChordNote* activeNote(int index) const;

	void saveSettings(QDomDocument& doc, QDomElement& element);
	void loadSettings(const QDomElement& element);

private:
	ChordNote* insertNote(int index);
	void setName(const QString& name);
	void updateNoteNames();

	QString m_name;
	std::vector<std::unique_ptr<ChordNote>> m_notes;

	friend class ChordTable;
};


/*! \brief The chords and scales of the current project
 *
 *  The audio threads read the table while rendering. All changes of its structure are therefore
 *  made by the functions of this class, which hold the audio engine's change lock. They must be
 *  called from the GUI thread.
 */
class LMMS_EXPORT ChordTable : public Model, public SerializingObject
{
	Q_OBJECT
public:
	ChordTable();

	int size() const { return static_cast<int>(m_chords.size()); }
	//! Returns nullptr if there is no such chord
	const Chord* chord(int index) const;
	//! Returns nullptr if there is no such chord
	const Chord* findByName(const QString& name, bool isScale) const;

	//! Returns the index of the chord with the given name. The given index is preferred
	//! if there are several, and returned if there is none.
	int resolveIndex(int index, const QString& name) const;

	//! Puts the chord names into a combo box model and keeps the same chord selected.
	//! \param removedChord see changed()
	void updateComboModel(ComboBoxModel& model, int removedChord = -1) const;

	//! Back to the built-in chords
	void reset();

	int addChord();
	int cloneChord(int index);
	bool removeChord(int index);
	void renameChord(int index, const QString& name);

	void addNote(int chordIndex);
	void cloneNote(int chordIndex, int noteIndex);
	bool removeNote(int chordIndex, int noteIndex);

	//! Turns MIDI keys played together into the distances of a chord, from low to high, so that only the
	//! keys played are in the chord. They count from the lowest C that was played or lies between the
	//! keys (G-B-D gives -5, -1, 2), or else from the C below the lowest key (E-G-B gives 4, 7, 11).
	//! Repeated keys count once. Keys more than ChordNote::MaxKeyDistance above that C are left
	//! out, and counted in \p leftOut.
	static std::vector<int> distancesFromKeys(std::vector<int> keys, int* leftOut = nullptr);
	//! Replaces all notes of a chord by new ones with the given distances and default settings
	bool setChordKeys(int chordIndex, const std::vector<int>& distances);
	//! Writes one chord into \p element, for restoreChord()
	bool saveChord(int chordIndex, QDomDocument& doc, QDomElement& element) const;
	//! Gives a chord back the name and notes saved by saveChord(). If the number of notes is the same,
	//! only their values change and their automation is kept.
	bool restoreChord(int chordIndex, const QDomElement& element);

	bool loadFile(const QString& fileName);
	bool saveFile(const QString& fileName);

	void saveSettings(QDomDocument& doc, QDomElement& element) override;
	void loadSettings(const QDomElement& element) override;
	QString nodeName() const override { return "ChordTable"; }

signals:
	//! Views have to let go of all chords and notes now
	void aboutToChange();
	//! Chords or notes were added, removed or replaced.
	//! \param removedChord index a removed chord had, or -1
	void changed(int removedChord);
	void chordRenamed(int index);

private:
	using Chords = std::vector<std::unique_ptr<Chord>>;

	Chords builtInChords();
	Chords readChords(const QDomElement& element);
	void replaceChords(Chords chords);
	int appendChord(std::unique_ptr<Chord> chord);
	void replaceNotes(int chordIndex, std::vector<std::unique_ptr<ChordNote>> notes);
	bool isValid(int chordIndex, int noteIndex) const;

	Chords m_chords;
};

} // namespace lmms

#endif // LMMS_CHORD_TABLE_H
