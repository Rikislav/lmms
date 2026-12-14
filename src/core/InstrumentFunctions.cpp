/*
 * InstrumentFunctions.cpp - models for instrument-function-tab
 *
 * Copyright (c) 2004-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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


#include "InstrumentFunctions.h"
#include "AudioEngine.h"
#include "ChordTable.h"
#include "embed.h"
#include "Engine.h"
#include "InstrumentTrack.h"
#include "lmms_math.h"
#include "PresetPreviewPlayHandle.h"

#include <QDomElement>

#include <algorithm>

namespace lmms
{

namespace
{

// The chord's name is saved next to its number, so it is also found in a table with a different order
void saveChordName(QDomElement& element, const QString& attribute, const ComboBoxModel& model)
{
	element.setAttribute(attribute, model.currentText());
}

void loadChordName(const QDomElement& element, const QString& attribute, ComboBoxModel& model)
{
	if (!element.hasAttribute(attribute)) { return; }
	model.setValue(Engine::chordTable()->resolveIndex(model.value(), element.attribute(attribute)));
}

} // namespace




InstrumentFunctionNoteStacking::InstrumentFunctionNoteStacking( Model * _parent ) :
	Model( _parent, tr( "Chords" ) ),
	m_chordsEnabledModel( false, this ),
	m_chordsModel( this, tr( "Chord type" ) ),
	m_chordRangeModel( 1.0f, 1.0f, 9.0f, 1.0f, this, tr( "Chord range" ) )
{
	updateChords();
	connect(Engine::chordTable(), &ChordTable::changed, this, &InstrumentFunctionNoteStacking::updateChords);
	connect(Engine::chordTable(), &ChordTable::chordRenamed, this, [this](int index)
	{
		m_chordsModel.replaceItem(index, Engine::chordTable()->chord(index)->getName());
	});
}




void InstrumentFunctionNoteStacking::updateChords(int removedChord)
{
	Engine::chordTable()->updateComboModel(m_chordsModel, removedChord);
}







void InstrumentFunctionNoteStacking::processNote( NotePlayHandle * _n )
{
	const int base_note_key = _n->key();
	// we add chord-subnotes to note if either note is a base-note and
	// arpeggio is not used or note is part of an arpeggio
	// at the same time we only add sub-notes if nothing of the note was
	// played yet, because otherwise we would add chord-subnotes every
	// time an audio-buffer is rendered...
	if( ( _n->origin() == NotePlayHandle::Origin::Arpeggio || ( _n->hasParent() == false && _n->instrumentTrack()->isArpeggioEnabled() == false ) ) &&
			_n->totalFramesPlayed() == 0 &&
			m_chordsEnabledModel.value() == true && ! _n->isReleased() )
	{
		// then insert sub-notes for chord
		const auto chord = Engine::chordTable()->chord(m_chordsModel.value());
		if (chord == nullptr) { return; }

		for( int octave_cnt = 0; octave_cnt < m_chordRangeModel.value(); ++octave_cnt )
		{
			const int sub_note_key_base = base_note_key + octave_cnt * KeysPerOctave;

			// process all notes in the chord
			for (int i = 0; i < chord->size(); ++i)
			{
				const auto chordNote = chord->note(i);
				if (!chordNote->m_activeModel.value()) { continue; }

				// add interval to sub-note-key
				const auto subNote = chordNote->applyTo(sub_note_key_base, _n->getVolume(), _n->getPanning());
				// The chord's notes can be in any order, so others may still be in range
				if (subNote.key < 0 || subNote.key >= NumKeys)
				{
					continue;
				}
				// create copy of base-note
				Note note_copy(_n->length(), 0, subNote.key, subNote.volume, subNote.panning, _n->detuning());

				// The note can only be shortened, as it is released together with the base note.
				// While a key is held, its length is not known and the note keeps sounding.
				auto frames = _n->frames();
				if (const float factor = chordNote->lengthFactor(); factor < 1.f)
				{
					frames = std::max<f_cnt_t>(1, static_cast<f_cnt_t>(static_cast<double>(frames) * factor));
				}

				// create sub-note-play-handle, only note is
				// different
				Engine::audioEngine()->addPlayHandle(
						NotePlayHandleManager::acquire( _n->instrumentTrack(), _n->offset(), frames, note_copy,
									_n, -1, NotePlayHandle::Origin::NoteStacking )
						);
			}
		}
	}
}




void InstrumentFunctionNoteStacking::saveSettings( QDomDocument & _doc, QDomElement & _this )
{
	m_chordsEnabledModel.saveSettings( _doc, _this, "chord-enabled" );
	m_chordsModel.saveSettings( _doc, _this, "chord" );
	saveChordName(_this, "chord-name", m_chordsModel);
	m_chordRangeModel.saveSettings( _doc, _this, "chordrange" );
}




void InstrumentFunctionNoteStacking::loadSettings( const QDomElement & _this )
{
	m_chordsEnabledModel.loadSettings( _this, "chord-enabled" );
	m_chordsModel.loadSettings( _this, "chord" );
	loadChordName(_this, "chord-name", m_chordsModel);
	m_chordRangeModel.loadSettings( _this, "chordrange" );
}







InstrumentFunctionArpeggio::InstrumentFunctionArpeggio( Model * _parent ) :
	Model( _parent, tr( "Arpeggio" ) ),
	m_arpEnabledModel( false ),
	m_arpModel( this, tr( "Arpeggio type" ) ),
	m_arpRangeModel( 1.0f, 1.0f, 9.0f, 1.0f, this, tr( "Arpeggio range" ) ),
	m_arpRepeatsModel( 1.0f, 1.0f, 8.0f, 1.0f, this, tr( "Note repeats" ) ),
	m_arpCycleModel( 0.0f, 0.0f, 6.0f, 1.0f, this, tr( "Cycle steps" ) ),
	m_arpSkipModel( 0.0f, 0.0f, 100.0f, 1.0f, this, tr( "Skip rate" ) ),
	m_arpMissModel( 0.0f, 0.0f, 100.0f, 1.0f, this, tr( "Miss rate" ) ),
	m_arpTimeModel( 200.0f, 25.0f, 2000.0f, 1.0f, 2000, this, tr( "Arpeggio time" ) ),
	m_arpGateModel( 100.0f, 1.0f, 200.0f, 1.0f, this, tr( "Arpeggio gate" ) ),
	m_arpDirectionModel( this, tr( "Arpeggio direction" ) ),
	m_arpModeModel( this, tr( "Arpeggio mode" ) )
{
	updateChords();
	connect(Engine::chordTable(), &ChordTable::changed, this, &InstrumentFunctionArpeggio::updateChords);
	connect(Engine::chordTable(), &ChordTable::chordRenamed, this, [this](int index)
	{
		m_arpModel.replaceItem(index, Engine::chordTable()->chord(index)->getName());
	});

	m_arpDirectionModel.addItem( tr( "Up" ), std::make_unique<PixmapLoader>( "arp_up" ) );
	m_arpDirectionModel.addItem( tr( "Down" ), std::make_unique<PixmapLoader>( "arp_down" ) );
	m_arpDirectionModel.addItem( tr( "Up and down" ), std::make_unique<PixmapLoader>( "arp_up_and_down" ) );
	m_arpDirectionModel.addItem( tr( "Down and up" ), std::make_unique<PixmapLoader>( "arp_up_and_down" ) );
	m_arpDirectionModel.addItem( tr( "Random" ), std::make_unique<PixmapLoader>( "arp_random" ) );
	m_arpDirectionModel.setInitValue( static_cast<float>(ArpDirection::Up) );

	m_arpModeModel.addItem( tr( "Free" ), std::make_unique<PixmapLoader>( "arp_free" ) );
	m_arpModeModel.addItem( tr( "Sort" ), std::make_unique<PixmapLoader>( "arp_sort" ) );
	m_arpModeModel.addItem( tr( "Sync" ), std::make_unique<PixmapLoader>( "arp_sync" ) );
}






void InstrumentFunctionArpeggio::updateChords(int removedChord)
{
	Engine::chordTable()->updateComboModel(m_arpModel, removedChord);
}




void InstrumentFunctionArpeggio::processNote( NotePlayHandle * _n )
{
	const int base_note_key = _n->key();
	if( _n->origin() == NotePlayHandle::Origin::Arpeggio ||
		_n->origin() == NotePlayHandle::Origin::NoteStacking ||
		!m_arpEnabledModel.value() ||
		_n->isReleased() )
	{
		return;
	}

	// Set master note if not playing arp note or it will play as an ordinary note
	_n->setMasterNote();

	const auto chord = Engine::chordTable()->chord(m_arpModel.value());
	const auto arpMode = static_cast<ArpMode>(m_arpModeModel.value());

	ConstNotePlayHandleList cnphv = NotePlayHandle::nphsOfInstrumentTrack(_n->instrumentTrack());

	if(arpMode != ArpMode::Free && cnphv.size() == 0 )
	{
		// maybe we're playing only a preset-preview-note?
		cnphv = PresetPreviewPlayHandle::nphsOfInstrumentTrack( _n->instrumentTrack() );
		if( cnphv.size() == 0 )
		{
			// still nothing found here, so lets return
			//return;
			cnphv.push_back( _n );
		}
	}

	// avoid playing same key for all
	// currently playing notes if sort mode is enabled
	if (arpMode == ArpMode::Sort && _n != cnphv.first()) { return; }

	const int cur_chord_size = chord != nullptr ? chord->activeSize() : 0;
	// Nothing to play if the chord has no notes or all are switched off
	if (cur_chord_size == 0) { return; }
	const int total_chord_size = cur_chord_size * cnphv.size();
	// how many notes are in a single chord (multiplied by range)
	const int singleNoteRange = static_cast<int>(cur_chord_size * m_arpRangeModel.value() * m_arpRepeatsModel.value());
	// how many notes are in the final chord
	const int range = arpMode == ArpMode::Sort ? singleNoteRange * cnphv.size() : singleNoteRange;

	if (arpMode == ArpMode::Sort)
	{
		std::sort(cnphv.begin(), cnphv.end(), [](const NotePlayHandle* a, const NotePlayHandle* b)
		{
			return a->key() < b->key();
		});
	}

	// number of frames that every note should be played
	const auto arp_frames = (f_cnt_t)(m_arpTimeModel.value() / 1000.0f * Engine::audioEngine()->outputSampleRate());
	const auto gated_frames = (f_cnt_t)(m_arpGateModel.value() * arp_frames / 100.0f);

	// used for calculating remaining frames for arp-note, we have to add
	// arp_frames-1, otherwise the first arp-note will not be setup
	// correctly... -> arp_frames frames silence at the start of every note!
	int cur_frame = (arpMode != ArpMode::Free ?
						cnphv.first()->totalFramesPlayed() :
						_n->totalFramesPlayed()) + arp_frames - 1;
	// used for loop
	f_cnt_t frames_processed = arpMode != ArpMode::Free ? cnphv.first()->noteOffset() : _n->noteOffset();

	while( frames_processed < Engine::audioEngine()->framesPerPeriod() )
	{
		const f_cnt_t remaining_frames_for_cur_arp = arp_frames - ( cur_frame % arp_frames );
		// does current arp-note fill whole audio-buffer or is the remaining time just
		// a short bit that we can discard?
		if( remaining_frames_for_cur_arp > Engine::audioEngine()->framesPerPeriod() ||
			_n->frames() - _n->totalFramesPlayed() < arp_frames / 5 )
		{
			// then we don't have to do something!
			break;
		}

		frames_processed += remaining_frames_for_cur_arp;

		// Skip notes randomly
		if (m_arpSkipModel.value() && fastRandInc(100.f) <= m_arpSkipModel.value())
		{
			frames_processed += arp_frames;
			cur_frame += arp_frames;
			continue;
		}

		auto dir = static_cast<ArpDirection>(m_arpDirectionModel.value());

		// Miss notes randomly. We intercept int dir and abuse it
		// after need.  :)
		if (m_arpMissModel.value() && fastRandInc(100.f) <= m_arpMissModel.value())
		{
			dir = ArpDirection::Random;
		}

		int cur_arp_idx = 0;
		// process according to arpeggio-direction...
		if (dir == ArpDirection::Up || dir == ArpDirection::Down)
		{
			cur_arp_idx = (cur_frame / arp_frames) % range;
		}
		else if ((dir == ArpDirection::UpAndDown || dir == ArpDirection::DownAndUp) && range > 1)
		{
			// imagine, we had to play the arp once up and then
			// once down -> makes 2 * range possible notes...
			// because we don't play the lower and upper notes
			// twice, we have to subtract 2
			// (with a single repeated note nothing is left, so avoid a division by zero)
			const int period = range * 2 - 2 * static_cast<int>(m_arpRepeatsModel.value());
			cur_arp_idx = period > 0 ? (cur_frame / arp_frames) % period : 0;
			// if greater than range, we have to play down...
			// looks like the code for arp_dir==DOWN... :)
			if (cur_arp_idx >= range)
			{
				cur_arp_idx = range - cur_arp_idx % (range - 1) - static_cast<int>(m_arpRepeatsModel.value());
			}
		}
		else if( dir == ArpDirection::Random )
		{
			// just pick a random chord-index
			cur_arp_idx = fastRandInc(range);
		}

		// Divide cur_arp_idx with wanted repeats. The repeat feature will not affect random notes.
		cur_arp_idx = static_cast<int>(cur_arp_idx / m_arpRepeatsModel.value());

		// Cycle notes
		if( m_arpCycleModel.value() && dir != ArpDirection::Random )
		{
			cur_arp_idx *= m_arpCycleModel.value() + 1;
			cur_arp_idx %= static_cast<int>(range / m_arpRepeatsModel.value());
		}

		// If ArpDirection::Down or ArpDirection::DownAndUp, invert the final range.
		if (dir == ArpDirection::Down || dir == ArpDirection::DownAndUp)
		{
			cur_arp_idx = static_cast<int>(range / m_arpRepeatsModel.value()) - cur_arp_idx - 1;
		}

		// now calculate final key for our arp-note
		int sub_note_base_key = 0;
		int chordIndex = 0;
		if (arpMode != ArpMode::Sort)
		{
			sub_note_base_key = base_note_key + (cur_arp_idx / cur_chord_size) * KeysPerOctave;
			chordIndex = cur_arp_idx % cur_chord_size;
		}
		else
		{
			const auto octaveDiv = std::div(cur_arp_idx, static_cast<int>(total_chord_size));
			const int octave = octaveDiv.quot;
			const auto arpDiv = std::div(octaveDiv.rem, static_cast<int>(cnphv.size()));
			const int arpIndex = arpDiv.rem;
			chordIndex = arpDiv.quot;
			sub_note_base_key = cnphv[arpIndex]->key() + octave * KeysPerOctave;
		}

		// Can only be missing if a note was switched off since the notes were counted
		const auto chordNote = chord->activeNote(chordIndex);
		if (chordNote == nullptr) { continue; }
		const auto subNote = chordNote->applyTo(sub_note_base_key, _n->getVolume(), _n->getPanning());

		// range-checking
		if (subNote.key >= NumKeys ||
			subNote.key < 0 ||
			Engine::audioEngine()->criticalXRuns() )
		{
			continue;
		}

		// create new arp-note

		// create sub-note-play-handle, only ptr to note is different
		// and is_arp_note=true
		Engine::audioEngine()->addPlayHandle(
				NotePlayHandleManager::acquire( _n->instrumentTrack(),
							frames_processed,
							std::max<f_cnt_t>(1, static_cast<f_cnt_t>(gated_frames * chordNote->lengthFactor())),
							Note(TimePos(0), TimePos(0), subNote.key, subNote.volume,
									subNote.panning, _n->detuning()),
							_n, -1, NotePlayHandle::Origin::Arpeggio )
				);

		// update counters
		frames_processed += arp_frames;
		cur_frame += arp_frames;
	}
}




void InstrumentFunctionArpeggio::saveSettings( QDomDocument & _doc, QDomElement & _this )
{
	m_arpEnabledModel.saveSettings( _doc, _this, "arp-enabled" );
	m_arpModel.saveSettings( _doc, _this, "arp" );
	saveChordName(_this, "arp-name", m_arpModel);
	m_arpRangeModel.saveSettings( _doc, _this, "arprange" );
	m_arpRepeatsModel.saveSettings( _doc, _this, "arprepeats" );
	m_arpCycleModel.saveSettings( _doc, _this, "arpcycle" );
	m_arpSkipModel.saveSettings( _doc, _this, "arpskip" );
	m_arpMissModel.saveSettings( _doc, _this, "arpmiss" );
	m_arpTimeModel.saveSettings( _doc, _this, "arptime" );
	m_arpGateModel.saveSettings( _doc, _this, "arpgate" );
	m_arpDirectionModel.saveSettings( _doc, _this, "arpdir" );
	m_arpModeModel.saveSettings( _doc, _this, "arpmode" );
}




void InstrumentFunctionArpeggio::loadSettings( const QDomElement & _this )
{
	m_arpEnabledModel.loadSettings( _this, "arp-enabled" );
	m_arpModel.loadSettings( _this, "arp" );
	loadChordName(_this, "arp-name", m_arpModel);
	m_arpRangeModel.loadSettings( _this, "arprange" );
	m_arpRepeatsModel.loadSettings( _this, "arprepeats" );
	m_arpCycleModel.loadSettings( _this, "arpcycle" );
	m_arpSkipModel.loadSettings( _this, "arpskip" );
	m_arpMissModel.loadSettings( _this, "arpmiss" );
	m_arpTimeModel.loadSettings( _this, "arptime" );
	m_arpGateModel.loadSettings( _this, "arpgate" );
	m_arpDirectionModel.loadSettings( _this, "arpdir" );
	m_arpModeModel.loadSettings( _this, "arpmode" );
}


} // namespace lmms
